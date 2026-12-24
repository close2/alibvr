// A DS3231: a clock with the address 68.  All numbers are hexadecimal.
//   RTC D2               connects the clock, and its pin INT/SQW
//   RTC SET 0E = 1C 88   changes registers: first register = values
//   RTC REG 00 = 30 59   compares registers.  xx is ignored.
//   RTC GONE             doesn't answer any longer
#include <stdlib.h>

#include "simulator.h"

#define COUNT 0x13
static uint8_t registers[COUNT], copy[7], pointer;
static int is_pointer, is_gone, seconds_written;
static intptr_t generation;
static open_drain_t *interrupt;

static int from_bcd(uint8_t c) {
  if ((c & 0xF) > 9 || c >> 4 > 9) report(0, "%02X isn't bcd", c);
  return (c >> 4) * 10 + (c & 0xF);
}
static uint8_t to_bcd(int n) { return n / 10 << 4 | n % 10; }

static void update_interrupt(void) {
  const uint8_t control = registers[0x0E];
  // Status: A1F, A2F.  Control: A1IE, A2IE at the same position.  INTCN: bit 2
  if (control & 4) pull_down(interrupt, control & registers[0x0F] & 3);
}

static int days(int month, int year) {
  static const uint8_t count[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return month == 2 && year % 4 == 0 ? 29 : count[(month - 1) % 12];
}

static void tick(void *param) {
  if ((intptr_t) param != generation) return;  // the seconds were changed
  after_us(1e6, tick, param);
  uint8_t *r = registers;
  int second = from_bcd(r[0]) + 1, minute = from_bcd(r[1]), hour = from_bcd(r[2] & 0x3F);
  int day = from_bcd(r[4]), month = from_bcd(r[5] & 0x1F), year = from_bcd(r[6]);
  if (r[2] & 0x40) return;  // The 12 hour mode is only for reading
  if (second > 59) second = 0, minute++;
  if (minute > 59) minute = 0, hour++;
  if (hour > 23) {
    hour = 0, day++;
    r[3] = r[3] % 7 + 1;
  }
  if (day > days(month, year)) day = 1, month++;
  if (month > 12) month = 1, year++;
  if (year > 99) year = 0, r[5] ^= 0x80;
  r[0] = to_bcd(second);
  r[1] = to_bcd(minute);
  r[2] = to_bcd(hour);
  r[4] = to_bcd(day);
  r[5] = (r[5] & 0x80) | to_bcd(month);
  r[6] = to_bcd(year);

  // Alarm 1.  Only those combinations of the mask bits are allowed.
  unsigned masks = 0;
  for (int i = 0; i < 4; i++) masks |= (r[7 + i] >> 7) << i;
  if (masks != 0xF && masks != 0xE && masks != 0xC && masks != 0x8 && masks != 0) {
    report(0, "alarm masks %X", masks);
  }
  int is_alarm = 1;
  for (int i = 0; i < 3; i++) if (!(masks & 1 << i) && r[7 + i] != r[i]) is_alarm = 0;
  if (!(masks & 8) && (r[10] & 0x3F) != (r[10] & 0x40 ? r[3] : r[4])) is_alarm = 0;
  if (is_alarm) r[0x0F] |= 1;
  update_interrupt();
}

static void start(int is_read, void *param) {
  (void) param;
  is_pointer = !is_read;
  memcpy(copy, registers, sizeof(copy));
}

static int write_byte(uint8_t c, void *param) {
  (void) param;
  if (is_gone) return 0;
  if (is_pointer) {
    if (c >= COUNT) report(0, "register %02X doesn't exist", c);
    pointer = c;
    is_pointer = 0;
    return 1;
  }
  switch (pointer) {
    case 0x0F:
      // The flags can only be cleared.  Bit 2 (busy) can't be written.
      registers[0x0F] = (registers[0x0F] & c & 0x83) | (registers[0x0F] & 4) | (c & 8);
      break;
    case 0x11: case 0x12:
      report(0, "the temperature can't be written");
      break;
    case 0:
      seconds_written = 1;
      after_us(1e6, tick, (void *) ++generation);  // The next second starts now
      // fallthrough
    default:
      registers[pointer] = c;
  }
  update_interrupt();
  pointer = (pointer + 1) % COUNT;
  return 1;
}

static uint8_t read_byte(void *param) {
  (void) param;
  if (is_gone) return 0xFF;
  const uint8_t c = pointer < sizeof(copy) ? copy[pointer] : registers[pointer];
  pointer = (pointer + 1) % COUNT;
  if (pointer == 0) memcpy(copy, registers, sizeof(copy));
  return c;
}

static void stop(void *param) {
  (void) param;
  if (!seconds_written) return;
  seconds_written = 0;
  const uint8_t *r = registers;
  const int month = from_bcd(r[5] & 0x1F), year = from_bcd(r[6]);
  if (from_bcd(r[0]) > 59 || from_bcd(r[1]) > 59 || from_bcd(r[2] & 0x3F) > 23 || r[3] < 1 || r[3] > 7 ||
      month < 1 || month > 12 || from_bcd(r[4]) < 1 || from_bcd(r[4]) > days(month, year)) {
    report(0, "invalid time");
  }
}

static const twi_functions_t functions = {start, write_byte, read_byte, stop};

static void on_interrupt(int is_low, void *param) {
  (void) param;
  if (is_low) report(0, "the avr pulls INT/SQW down");
}

static int command(const char *line) {
  char pin[4];
  unsigned first;
  int used = 0;
  if (strncmp(line, "RTC ", 4) != 0) return 0;
  if (sscanf(line, "RTC SET %x =%n", &first, &used) == 1 && used) {
    parse_bytes(line + used, registers + first, COUNT - first);
    update_interrupt();
  } else if (sscanf(line, "RTC REG %x =%n", &first, &used) == 1 && used) {
    int ok = 1;
    char text[4];
    for (const char *c = line + used; sscanf(c, " %3s", text) == 1; c += 3, first++) {
      if (strcmp(text, "xx") == 0) continue;
      if (strtoul(text, NULL, 16) != registers[first]) {
        ok = 0;
        printf("register %02X is %02X\n", first, registers[first]);
      }
    }
    report(ok, "registers");
  } else if (strcmp(line, "RTC GONE") == 0) {
    is_gone = 1;
  } else if (sscanf(line, "RTC %2s", pin) == 1) {
    // The values after power on
    static const uint8_t initial[COUNT] = {0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0x1C, 0x88};
    memcpy(registers, initial, COUNT);
    interrupt = open_drain(pin, on_interrupt, NULL, 0);
    twi_device(0x68, &functions, NULL);
    after_us(1e6, tick, (void *) generation);
  }
  return 1;
}
DEVICE(command)
