// A row of MAX7219.
//
//   MAX7219 B2 2                        connects 2 chips.  CS / LOAD: B2
//   MAX7219 0 = 01 02 03 04 05 06 07 08 the registers DIG0 - DIG7 of the first chip.  The
//                                       display must be on.
//   MAX7219 SETTINGS 7 7                scan limit and intensity of all chips (decimal)
//   MAX7219 OFF                         all chips must be in shutdown mode
//   MAX7219 SHOW                        draws the segments (to look at them)
#include "simulator.h"

typedef struct {
  uint8_t shift[2];  // The older byte is the first one.
  uint8_t registers[16];
} chip_t;
static chip_t chips[32];
static unsigned count, received;

enum { DECODE = 9, INTENSITY, SCAN_LIMIT, SHUTDOWN, TEST = 15 };

static void execute(unsigned number) {
  chip_t *chip = &chips[number];
  const uint8_t address = chip->shift[0] & 0xF, value = chip->shift[1];
  if (address == 13 || address == 14) report(0, "max7219: register %u doesn't exist", address);
  if (address == SCAN_LIMIT && value > 7) report(0, "max7219: scan limit %u", value);
  if (address == INTENSITY && value > 15) report(0, "max7219: intensity %u", value);
  const int was_on = chip->registers[SHUTDOWN] & 1;
  chip->registers[address] = value;
  if (address == SHUTDOWN && (value & 1) && !was_on) {
    if (chip->registers[TEST] || chip->registers[DECODE]) report(0, "max7219: test or decode mode");
    for (int i = 1; i <= 8; i++) {
      if (chip->registers[i] == 0xA5) report(0, "max7219: random digits are visible");
    }
  }
}

static void on_select(int is_selected, void *param) {
  (void) param;
  if (is_selected) {
    received = 0;
    return;
  }
  if (received != 2 * count) report(0, "max7219: %u bytes for %u chips", received, count);
  for (unsigned i = 0; i < count; i++) execute(i);
}

static int on_byte(uint8_t c, void *param) {
  (void) param;
  // Data is read when the clock rises: mode 0 and 3.  At most 10 MHz.
  const uint8_t spcr = avr->data[0x4C];
  const uint8_t mode = spcr >> 2 & 3;
  if (mode != 0 && mode != 3) report(0, "max7219: wrong mode %u", mode);
  if (spcr & 0x20) report(0, "max7219: lsb first");
  for (unsigned i = 0; i < count; i++) {
    const uint8_t out = chips[i].shift[0];
    chips[i].shift[0] = chips[i].shift[1];
    chips[i].shift[1] = c;
    c = out;
  }
  received++;
  return -1;
}

static void show(void) {
  for (int row = 0; row < 3; row++) {
    for (unsigned i = 0; i < count; i++) {
      for (int digit = 8; digit > 0; digit--) {
        const uint8_t s = chips[i].registers[digit];
        if (row == 0) printf(" %c   ", s & 0x40 ? '_' : ' ');
        else if (row == 1) printf("%c%c%c  ", s & 2 ? '|' : ' ', s & 1 ? '_' : ' ', s & 0x20 ? '|' : ' ');
        else printf("%c%c%c%c ", s & 4 ? '|' : ' ', s & 8 ? '_' : ' ', s & 0x10 ? '|' : ' ', s & 0x80 ? '.' : ' ');
      }
    }
    printf("\n");
  }
}

static int command(const char *line) {
  char select[4];
  unsigned number, limit, intensity;
  int used = 0;
  uint8_t expected[8];
  if (sscanf(line, "MAX7219 %u =%n", &number, &used) == 1 && used) {
    const uint8_t *r = chips[number].registers;
    const unsigned n = parse_bytes(line + used, expected, 8);
    report(n == 8 && memcmp(expected, r + 1, 8) == 0 && r[SHUTDOWN] == 1 && !r[DECODE] && !r[TEST],
           "max7219 %u: %02X %02X %02X %02X %02X %02X %02X %02X", number, r[1], r[2], r[3], r[4], r[5],
           r[6], r[7], r[8]);
  } else if (sscanf(line, "MAX7219 SETTINGS %u %u", &limit, &intensity) == 2) {
    for (unsigned i = 0; i < count; i++) {
      const uint8_t *r = chips[i].registers;
      report(r[SCAN_LIMIT] == limit && r[INTENSITY] == intensity, "max7219 %u: scan limit %u, intensity %u",
             i, r[SCAN_LIMIT], r[INTENSITY]);
    }
  } else if (strcmp(line, "MAX7219 OFF") == 0) {
    for (unsigned i = 0; i < count; i++) report(!(chips[i].registers[SHUTDOWN] & 1), "max7219 %u: off", i);
  } else if (strcmp(line, "MAX7219 SHOW") == 0) {
    show();
  } else if (sscanf(line, "MAX7219 %2s %u", select, &count) == 2) {
    for (unsigned i = 0; i < count; i++) {
      memset(chips[i].registers, 0xA5, sizeof(chips[i].registers));
      chips[i].registers[SHUTDOWN] = 0;
    }
    spi_device(select, on_select, on_byte, NULL);
  } else {
    return 0;
  }
  return 1;
}
DEVICE(command)
