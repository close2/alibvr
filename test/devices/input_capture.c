// A signal generator.
//   SIGNAL B0 100 200 5   5 times: 100 us high, 200 us low
//   GLITCH B0 3 4         3 cycles high, 4 cycles low, 3 cycles high
// A new signal replaces the old one.
#include "simulator.h"

static char pin[4];
static double times[2], next;
static unsigned edges, position, generation;

static void change(void *param) {
  if ((uintptr_t) param != generation || position == edges) return;
  set_pin(pin, !(position & 1));
  next += times[position & 1];
  position++;
  after_us(next - micros(), change, param);
}

static int command(const char *line) {
  unsigned count;
  if (sscanf(line, "SIGNAL %2s %lf %lf %u", pin, &times[0], &times[1], &count) == 4) {
    edges = 2 * count;
  } else if (sscanf(line, "GLITCH %2s %lf %lf", pin, &times[0], &times[1]) == 3) {
    for (int i = 0; i < 2; i++) times[i] *= 1e6 / avr->frequency;
    edges = 4;
  } else {
    return 0;
  }
  position = 0;
  next = micros() + 50;
  after_us(50, change, (void *) (uintptr_t) ++generation);
  return 1;
}
DEVICE(command)
