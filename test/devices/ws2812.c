// A strip of WS2812 leds.  Checks every pulse.
//
//   WS2812 D6 8.9 280    connects a strip.  8.9: a longer pause between two bits is a
//                        reset for some leds (us).  280: a pause which is a reset for all.
//   WS2812 PAUSE 50      changes the first limit
//   WS2812 = 00 FF 00    the leds must have received exactly those bytes since the last
//                        command (hexadecimal)
//   WS2812 COUNT 300     the same, but only the number of bytes is compared
#include "simulator.h"

// Limits in ns.
// - WS2812:    http://www.adafruit.com/datasheets/WS2812.pdf
// - WS2812B:   0.4 / 0.85, 0.8 / 0.45 us, all +- 150 ns, reset > 50 us
// - V5:        220 - 380, 580 - 1000, reset > 280 us
// - SK6812:    0.3 / 0.9, 0.6 / 0.6 us, all +- 150 ns, reset > 80 us
// The maximum of the low times isn't checked: datasheets and reality differ, and only a
// reset ends the transfer (see cpldcpu.github.io, "Understanding the WS2812").
typedef struct {
  const char *name;
  double high_0_min, high_0_max, low_0_min;
  double high_1_min, high_1_max, low_1_min;
} chip_t;
static const chip_t chips[] = {
  {"WS2812", 200, 500, 650, 550, 850, 450},
  {"WS2812B", 250, 550, 700, 650, 950, 300},
  {"WS2812B-V5", 220, 380, 580, 580, 1000, 580},
  {"SK6812", 150, 450, 750, 450, 750, 450},
};
#define CHIPS (sizeof(chips) / sizeof(chips[0]))

static char pin[4];
static double max_gap, reset;
static avr_cycle_count_t rise, fall;
static uint8_t bytes[4096];
static unsigned bit_count;
static double longest_gap;
static unsigned errors;
static double shortest[2], longest[2];

static double ns(avr_cycle_count_t cycles) { return cycles * 1e9 / avr->frequency; }

static void error(const char *text, double value) {
  if (errors++ < 5) report(0, "ws2812 bit %u: %s: %.0f ns", bit_count, text, value);
}

static void on_change(int value, void *param) {
  (void) param;
  if (value) {
    rise = avr->cycle;
    if (bit_count == 0) return;
    const double low = ns(rise - fall);
    const int bit = bytes[(bit_count - 1) / 8] >> (7 - (bit_count - 1) % 8) & 1;
    for (unsigned i = 0; i < CHIPS; i++) {
      if (low < (bit ? chips[i].low_1_min : chips[i].low_0_min) - 0.1) error(chips[i].name, low);
    }
    if (low > longest_gap) longest_gap = low;
    if (low > max_gap * 1000) error("pause", low);
    return;
  }
  fall = avr->cycle;
  const double high = ns(fall - rise);
  // The threshold of real chips is between 563 and 625 ns.
  const int bit = high > 563;
  for (unsigned i = 0; i < CHIPS; i++) {
    const chip_t *c = &chips[i];
    if (high < (bit ? c->high_1_min : c->high_0_min) - 0.1 ||
        high > (bit ? c->high_1_max : c->high_0_max) + 0.1) error(c->name, high);
  }
  if (shortest[bit] == 0 || high < shortest[bit]) shortest[bit] = high;
  if (high > longest[bit]) longest[bit] = high;
  if (bit_count < sizeof(bytes) * 8) {
    if (bit_count % 8 == 0) bytes[bit_count / 8] = 0;
    bytes[bit_count / 8] |= bit << (7 - bit_count % 8);
  }
  bit_count++;
}

static void check(int same) {
  const double pause = ns(avr->cycle - fall) / 1000;
  report(same && errors == 0 && pause >= reset,
         "ws2812: %u bits (first byte %02X), 0: %.0f - %.0f ns, 1: %.0f - %.0f ns, longest pause: %.1f us, reset: %.0f us",
         bit_count, bytes[0], shortest[0], longest[0], shortest[1], longest[1], longest_gap / 1000, pause);
  bit_count = errors = 0;
  longest_gap = 0;
}

static int command(const char *line) {
  unsigned count;
  uint8_t expected[64];
  if (strncmp(line, "WS2812 = ", 9) == 0) {
    count = parse_bytes(line + 9, expected, sizeof(expected));
    check(bit_count == count * 8 && memcmp(bytes, expected, count) == 0);
  } else if (sscanf(line, "WS2812 COUNT %u", &count) == 1) {
    check(bit_count == count * 8);
  } else if (sscanf(line, "WS2812 PAUSE %lf", &max_gap) == 1) {
  } else if (sscanf(line, "WS2812 %2s %lf %lf", pin, &max_gap, &reset) == 3) {
    on_pin_change(pin, on_change, NULL);
  } else {
    return 0;
  }
  return 1;
}
DEVICE(command)
