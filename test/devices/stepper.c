// Stepper motors, which verify the signals and count the steps.  (Numbers are decimal.)
//   STEPPER 0 D4 D5 D6 1.9 0.65  motor 0 with a step/direction driver: the pins step, direction
//                         and enable (or --), the minimum high and low time of step, and the
//                         setup and hold time of direction and enable.  All in us.
//                         A4988: 1 0.2    DRV8825: 1.9 0.65
//   COILS 1 B0 B1 C2 D3 1 motor 1 with 4 coils.  1: half steps, 2: full steps
//   POSITION 0 100        compares the number of steps in both directions
//   POWER 0 1             does the motor currently have power?
//   LOG 0                 starts a new measurement
//   RAMP 0 1000 2000 100  verifies the times of all steps since LOG: maximum speed,
//                         acceleration, and the period of the timer in us
//   MAX_CYCLES 7 400      the longest irq handler of vector 7 needed less than 400 cycles
#include <math.h>
#include <stdlib.h>

#include <simavr/sim_interrupts.h>

#include "simulator.h"

#define MAX_LOG 30000

typedef struct {
  char pins[4][4];
  int coils, has_enable;
  double pulse, setup;
  double rise, fall, change;  // of step, and the last change of direction or enable
  int direction, enabled;
  int state[4], step_size, number, is_pending;
  long position;
  double log[MAX_LOG];
  int log_length;
} motor_t;
static motor_t motors[4];

static void made_step(motor_t *m, int direction) {
  m->position += direction;
  if (m->log_length < MAX_LOG) m->log[m->log_length++] = micros();
}

// ---- step and direction
static void on_step(int value, void *param) {
  motor_t *m = param;
  const double now = micros();
  if (value) {
    if (now - m->fall < m->pulse) report(0, "step is only low for %.2f us", now - m->fall);
    if (now - m->change < m->setup) report(0, "setup time is only %.2f us", now - m->change);
    if (!m->enabled) report(0, "step without power");
    m->rise = now;
    made_step(m, m->direction ? 1 : -1);
  } else {
    if (now - m->rise < m->pulse) report(0, "step is only high for %.2f us", now - m->rise);
    m->fall = now;
  }
}

static void changed(motor_t *m) {
  m->change = micros();
  if (m->change - m->rise < m->setup) report(0, "hold time is only %.2f us", m->change - m->rise);
}
static void on_direction(int value, void *param) {
  ((motor_t *) param)->direction = value;
  changed(param);
}
static void on_enable(int value, void *param) {
  ((motor_t *) param)->enabled = !value;
  changed(param);
}

// ---- 4 coils.  The position of the magnetic field in half steps, or -1.
static int field(const int *state) {
  static const int fields[16] = {-1, 0, 2, 1, 4, -1, 3, -1, 6, 7, -1, -1, 5, -1, -1, -1};
  return fields[state[0] | state[1] << 1 | state[2] << 2 | state[3] << 3];
}

static void check_coils(void *param) {
  motor_t *m = param;
  m->is_pending = 0;
  if (!(m->state[0] || m->state[1] || m->state[2] || m->state[3])) {
    m->enabled = 0;
    return;
  }
  m->enabled = 1;
  const int number = field(m->state);
  if (number < 0) {
    report(0, "impossible coils: %d%d%d%d", m->state[0], m->state[1], m->state[2], m->state[3]);
    return;
  }
  if (m->step_size == 2 && !(number & 1)) report(0, "full steps with a single coil");
  if (m->number >= 0 && number != m->number) {
    const int difference = (number - m->number + 8) % 8;
    if (difference == m->step_size) made_step(m, 1);
    else if (difference == 8 - m->step_size) made_step(m, -1);
    else report(0, "the motor can't follow: %d -> %d", m->number, number);
  }
  m->number = number;
}

static void on_coil(int value, void *param) {
  int *state = param;
  *state = value;
  for (int i = 0; i < 4; i++) {
    motor_t *m = &motors[i];
    if (state < m->state || state >= m->state + 4 || m->is_pending) continue;
    // The pins may be on different ports.
    m->is_pending = 1;
    after_us(100e6 / avr->frequency, check_coils, m);
  }
}

// ---- measurements
static void check_ramp(const motor_t *m, double speed, double acceleration, double tick) {
  const double *t = m->log;
  const int n = m->log_length;
  if (n < 4) {
    report(0, "only %d steps", n);
    return;
  }
  // Steps are only possible at a tick.  This is unavoidable for a single one, but not for
  // the average of 10 steps.
  double shortest = 1e9, fastest = 0;
  for (int i = 1; i < n; i++) shortest = fmin(shortest, t[i] - t[i - 1]);
  for (int i = 10; i < n; i++) fastest = fmax(fastest, 10e6 / (t[i] - t[i - 10] + tick));
  report(shortest > 1e6 / speed - 1.1 * tick, "shortest time between two steps: %.0f us", shortest);
  report(fastest <= speed * 1.001, "highest speed: %.0f steps/s", fastest);

  // step k = a * t^2 / 2, until half of the way or the maximum speed is reached.
  // The smallest change of the speed is 1/65536 steps per tick, and the highest speed has to be
  // a multiple of the acceleration.
  const double precision = 1e6 / tick / 65536 / speed;
  const double full = speed * speed / 2 / acceleration;
  const int ramp = full < n / 2.0 ? full : n / 2;
  if (full < n / 3.0) {
    const double middle = 1e6 * (n / 3) / (t[n / 3 * 2] - t[n / 3]);
    report(middle > (0.985 - 4 * precision) * speed, "speed in the middle: %.1f steps/s", middle);
  }
  const double first = 1e6 * sqrt(2 / acceleration);
  double error_up = 0, error_down = 0, tolerance = 0;
  for (int k = 1; k < ramp; k++) {
    const double expected = 1e6 * sqrt(2 * k / acceleration);
    const double up = t[k - 1] - t[0] + first, down = t[n - 1] - t[n - 1 - k];
    error_up = fmax(error_up, fabs(up - expected));
    error_down = fmax(error_down, fabs(down - expected));
    // The speed of slow motors changes in bigger steps: allow the time of one motor step.
    tolerance = (0.03 + precision) * expected + 35 * tick + 1e6 / speed;
  }
  report(error_up < tolerance, "acceleration: %.1f ms wrong", error_up / 1000);
  report(error_down < tolerance, "deceleration: %.1f ms wrong", error_down / 1000);
}

static avr_cycle_count_t irq_start;
static unsigned irq_max;
static unsigned long irq_sum, irq_count;
static void on_irq(struct avr_irq_t *irq, uint32_t value, void *param) {
  (void) irq, (void) param;
  if (value) {
    irq_start = avr->cycle;
  } else if (irq_start) {
    const unsigned cycles = avr->cycle - irq_start;
    irq_sum += cycles;
    irq_count++;
    if (cycles > irq_max) irq_max = cycles;
  }
}

static int command(const char *line) {
  unsigned n, step_size, vector, max;
  char p[4][4];
  double a, b, c;
  long position;
  if (sscanf(line, "STEPPER %u %2s %2s %2s %lf %lf", &n, p[0], p[1], p[2], &a, &b) == 6) {
    motor_t *m = &motors[n];
    m->pulse = a;
    m->setup = b;
    m->rise = m->fall = m->change = -1e6;
    m->enabled = 1;
    on_pin_change(p[0], on_step, m);
    on_pin_change(p[1], on_direction, m);
    if (p[2][0] != '-') {
      m->enabled = 0;  // pull up resistor
      on_pin_change(p[2], on_enable, m);
    }
    return 1;
  }
  if (sscanf(line, "COILS %u %2s %2s %2s %2s %u", &n, p[0], p[1], p[2], p[3], &step_size) == 6) {
    motor_t *m = &motors[n];
    m->step_size = step_size;
    m->number = -1;
    for (int i = 0; i < 4; i++) on_pin_change(p[i], on_coil, &m->state[i]);
    return 1;
  }
  if (sscanf(line, "POSITION %u %ld", &n, &position) == 2) {
    report(motors[n].position == position, "position: %ld", motors[n].position);
    return 1;
  }
  if (sscanf(line, "POWER %u %u", &n, &max) == 2) {
    report(motors[n].enabled == (int) max, "power: %d", motors[n].enabled);
    return 1;
  }
  if (sscanf(line, "LOG %u", &n) == 1) {
    motors[n].log_length = 0;
    return 1;
  }
  if (sscanf(line, "RAMP %u %lf %lf %lf", &n, &a, &b, &c) == 4) {
    check_ramp(&motors[n], a, b, c);
    return 1;
  }
  if (sscanf(line, "MAX_CYCLES %u %u", &vector, &max) == 2) {
    if (max == 0) {
      avr_irq_register_notify(avr_get_interrupt_irq(avr, vector) + AVR_INT_IRQ_RUNNING, on_irq, NULL);
    } else {
      report(irq_count > 0 && irq_max < max, "irq handler: at most %u cycles, average %lu", irq_max,
             irq_count ? irq_sum / irq_count : 0);
    }
    return 1;
  }
  return 0;
}
DEVICE(command)
