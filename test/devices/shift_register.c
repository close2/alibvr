// Shift registers (74HC595).
//
//   HC595 B1 2 D7    connects 2 of them.  Latch: B1, output enable: D7
//   HC595 B1 2 -     the same without output enable (connected with GND)
//   HC595 = 01 80    compares the outputs, starting with the chip next to the avr
//   HC595 OFF        the outputs must be disabled
//   HC595 LATCHED 3  the number of rising edges of the latch since the last command
#include <simavr/sim_io.h>

#include "simulator.h"

static unsigned count, latched, received;
static uint8_t shift[32], outputs[32];
static char enable[4];
static int has_latched, has_received;

static int is_enabled(void) { return enable[0] == '-' || !(pin_irq(enable)->value & 1); }

static void on_latch(int value, void *param) {
  (void) param;
  if (!value) {
    received = 0;
    return;
  }
  memcpy(outputs, shift, sizeof(outputs));
  // The state after power on is unknown.
  if (!has_latched && enable[0] != '-' && is_enabled()) report(0, "outputs enabled before init");
  has_latched = 1;
  // init() switches the latch from "not connected" to high.
  if (!has_received) return;
  if (received != count) report(0, "%u bytes instead of %u", received, count);
  latched++;
}

static int on_byte(uint8_t c, void *param) {
  (void) param;
  // Data is read when the clock rises: mode 0 and 3.  Q7 receives the first bit.
  const uint8_t spcr = avr->data[0x4C];
  const uint8_t mode = spcr >> 2 & 3;
  if (mode != 0 && mode != 3) report(0, "hc595: wrong mode %u", mode);
  if (spcr & 0x20) report(0, "hc595: lsb first");
  memmove(shift + 1, shift, sizeof(shift) - 1);
  shift[0] = c;
  received++;
  has_received = 1;
  return -1;
}

static int command(const char *line) {
  char latch[4];
  uint8_t expected[32];
  unsigned number;
  if (strncmp(line, "HC595 = ", 8) == 0) {
    number = parse_bytes(line + 8, expected, sizeof(expected));
    report(number == count && is_enabled() && memcmp(expected, outputs, count) == 0,
           "hc595: %02X %02X %02X", outputs[0], outputs[1], outputs[2]);
  } else if (strcmp(line, "HC595 OFF") == 0) {
    report(!is_enabled(), "hc595: off");
  } else if (sscanf(line, "HC595 LATCHED %u", &number) == 1) {
    report(latched == number, "hc595: latched %u times", latched);
    latched = 0;
  } else if (sscanf(line, "HC595 %2s %u %2s", latch, &count, enable) == 3) {
    memset(shift, 0xA5, sizeof(shift));
    memset(outputs, 0x5A, sizeof(outputs));
    on_pin_change(latch, on_latch, NULL);
    spi_device(NULL, NULL, on_byte, NULL);
  } else {
    return 0;
  }
  return 1;
}
DEVICE(command)
