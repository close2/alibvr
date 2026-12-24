// A remote control with a receiver module, and something which receives the light of a led.
// Protocol: https://www.sbprojects.net/knowledge/ir/nec.php
//   IR_MODULE D4                  connects the output of the receiver module (high if idle)
//   IR_SEND 00 FF 30 CF = 100 0   sends 4 bytes.  All times are 100% of the correct ones, and
//                                 the module makes pulses 0 us longer (decimal, may be < 0)
//   IR_ABORT 00 FF 30 CF = 20     only the first 20 bits
//   IR_REPEAT 100 0               sends a repeat code
//   IR_RAW 9000 4500 560          light, pause, light,... in us
//   IR_LED D3                     connects the led
//   IR_EXPECT 00 FF 30 CF         the led must have sent this frame (the oldest one)
//   IR_EXPECT REPEAT
//   IR_GAP 110                    ms between the start of the last two frames
#include <math.h>
#include <stdlib.h>

#include "simulator.h"

// ---------------------------------------------------------------- remote control
static char module_pin[4];
static double raw[256];  // light, pause, light,...
static unsigned raw_count, raw_position;
static int is_sending;

static void next_level(void *param) {
  (void) param;
  if (raw_position == raw_count) {
    set_pin(module_pin, 1);
    is_sending = 0;
    return;
  }
  set_pin(module_pin, raw_position & 1);
  after_us(raw[raw_position++], next_level, NULL);
}

static void add(double light, double pause) {
  raw[raw_count++] = light;
  raw[raw_count++] = pause;
}

static void transmit(double percent, double stretch) {
  if (is_sending) report(0, "the last code hasn't been finished");
  for (unsigned i = 0; i < raw_count; i++) {
    raw[i] = raw[i] * percent / 100 + (i & 1 ? -stretch : stretch);
  }
  is_sending = 1;
  raw_position = 0;
  next_level(NULL);
}

static void add_frame(const uint8_t *bytes, unsigned bits) {
  add(9000, 4500);
  for (unsigned i = 0; i < bits; i++) add(562.5, bytes[i / 8] >> (i % 8) & 1 ? 1687.5 : 562.5);
  if (bits == 32) add(562.5, 100);
}

// ---------------------------------------------------------------- led
typedef struct { double start, length; } burst_t;
static burst_t bursts[512];
static unsigned burst_count, burst_position;
static double burst_start, last_rise, last_fall, starts[2];
static unsigned carrier_count;
static double on_time;

static void end_of_burst(void) {
  if (carrier_count == 0) return;
  if (burst_count < 512) bursts[burst_count++] = (burst_t) {burst_start, last_fall - burst_start};
  if (carrier_count > 5) {
    const double period = (last_rise - burst_start) / (carrier_count - 1);
    const double duty = on_time / carrier_count / period;
    if (period < 1e6 / 38800 || period > 1e6 / 37200) report(0, "carrier: %.0f Hz", 1e6 / period);
    if (duty < 0.27 || duty > 0.36) report(0, "duty cycle: %.0f%%", duty * 100);
  }
  carrier_count = 0;
  on_time = 0;
}

static void on_led(int value, void *param) {
  (void) param;
  const double now = micros();
  if (value) {
    if (now - last_rise > 60) {
      end_of_burst();
      burst_start = now;
    }
    last_rise = now;
    carrier_count++;
  } else {
    if (now - last_rise > 20) report(0, "the led was on for %.0f us", now - last_rise);
    on_time += now - last_rise;
    last_fall = now;
  }
}

// Difference between simavr 1.6 and a real chip:  if a pwm output is disconnected (COM2B1:0
// are 0) the pin must immediately have the value of PORTD.  simavr keeps the last level.
#define TCCR2A 0xB0
#define DDRD 0x2A
#define PORTD 0x2B
static void after_tccr2a(avr_t *a, avr_io_addr_t address, uint8_t value, void *param) {
  (void) address, (void) param;
  if (!(value & 0x30) && a->data[DDRD] & 1 << 3) set_pin("D3", a->data[PORTD] >> 3 & 1);
}

static int is_about(double value, double expected, double tolerance) {
  return fabs(value - expected) <= tolerance;
}

// The time from the start of this burst to the next one
static double period(unsigned i) { return i + 1 < burst_count ? bursts[i + 1].start - bursts[i].start : 1e9; }

static void expect(const uint8_t *bytes) {  // NULL: repeat code
  end_of_burst();
  const unsigned first = burst_position;
  const unsigned length = bytes ? 34 : 2;
  if (burst_count - first < length) {
    report(0, "only %u pulses", burst_count - first);
    return;
  }
  burst_position += length;
  starts[0] = starts[1];
  starts[1] = bursts[first].start;
  int ok = is_about(bursts[first].length, 9000, 300) &&
           is_about(period(first), bytes ? 13500 : 11250, 300);
  uint8_t received[4] = {0};
  for (unsigned i = 1; i < length; i++) {
    ok = ok && is_about(bursts[first + i].length, 562, 110);
    if (i > 32 || !bytes) continue;
    const double p = period(first + i);
    ok = ok && (is_about(p, 1125, 130) || is_about(p, 2250, 130));
    if (p > 1700) received[(i - 1) / 8] |= 1 << ((i - 1) % 8);
  }
  if (!ok) {
    printf("times:");
    for (unsigned i = 0; i < length; i++) printf(" %.0f/%.0f", bursts[first + i].length, period(first + i));
    printf("\n");
  }
  if (bytes) ok = ok && memcmp(bytes, received, 4) == 0;
  report(ok, "led: %02X %02X %02X %02X", received[0], received[1], received[2], received[3]);
}

static int command(const char *line) {
  char pin[4];
  uint8_t bytes[4];
  unsigned bits;
  double percent, stretch;
  const char *settings = strchr(line, '=');
  raw_count = is_sending ? raw_count : 0;
  if (sscanf(line, "IR_MODULE %2s", module_pin) == 1) {
    set_pin(module_pin, 1);
  } else if (sscanf(line, "IR_LED %2s", pin) == 1) {
    last_rise = -1e6;
    avr_register_io_write(avr, TCCR2A, after_tccr2a, NULL);
    on_pin_change(pin, on_led, NULL);
  } else if (strncmp(line, "IR_SEND ", 8) == 0) {
    parse_bytes(line + 8, bytes, 4);
    if (sscanf(settings + 1, "%lf %lf", &percent, &stretch) != 2) return 0;
    add_frame(bytes, 32);
    transmit(percent, stretch);
  } else if (strncmp(line, "IR_ABORT ", 9) == 0) {
    parse_bytes(line + 9, bytes, 4);
    if (sscanf(settings + 1, "%u", &bits) != 1) return 0;
    add_frame(bytes, bits);
    transmit(100, 0);
  } else if (sscanf(line, "IR_REPEAT %lf %lf", &percent, &stretch) == 2) {
    add(9000, 2250);
    add(562.5, 100);
    transmit(percent, stretch);
  } else if (strncmp(line, "IR_RAW ", 7) == 0) {
    int used;
    for (const char *c = line + 7; sscanf(c, " %lf%n", &raw[raw_count], &used) == 1; c += used) raw_count++;
    transmit(100, 0);
  } else if (strcmp(line, "IR_EXPECT REPEAT") == 0) {
    expect(NULL);
  } else if (strncmp(line, "IR_EXPECT ", 10) == 0) {
    parse_bytes(line + 10, bytes, 4);
    expect(bytes);
  } else if (sscanf(line, "IR_GAP %lf", &percent) == 1) {
    const double gap = (starts[1] - starts[0]) / 1000;
    report(is_about(gap, percent, 1), "gap: %.1f ms", gap);
  } else {
    return 0;
  }
  return 1;
}
DEVICE(command)
