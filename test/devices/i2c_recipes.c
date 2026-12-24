// Simple twi devices for test/sim/i2c_recipes.cpp.  All numbers are hexadecimal.
//   TWI 48 1               adds a device.  1: the first byte is the number of a register
//                          with 1 byte, 2: registers with 2 bytes, 0: no registers
//   TWI 48 READ 00 = 19 80 the bytes which are read from this register
//   TWI 48 SENT = 01 C3    all bytes since the last SENT
//   TWI 27 TEXT = Hello    the characters which a PCF8574 has sent to an HD44780
#include "simulator.h"

typedef struct {
  uint8_t address, memory[512], sent[64], pointer;
  int size, position, first;
  unsigned count;
  // HD44780
  int pins, nibbles, is_8_bit, high;
  char text[64];
  unsigned length;
} device_t;
static device_t devices[8];
static unsigned count;

static void start(int is_read, void *param) {
  device_t *d = param;
  d->first = !is_read;
  d->position = 0;
}

static void on_lcd(device_t *d, uint8_t c) {
  const int is_edge = d->pins & 4 && !(c & 4);
  if (is_edge && (d->pins & 0xFB) != (c & 0xFB)) report(0, "lcd: pins and enable change together");
  d->pins = c;
  if (!is_edge) return;
  const int nibble = c >> 4;
  if (c & 2) report(0, "lcd: read");
  if (d->nibbles < 4) {  // initialization
    static const int expected[] = {3, 3, 3, 2};
    if (c & 1 || nibble != expected[d->nibbles]) report(0, "lcd: initialization");
    d->nibbles++;
  } else if (d->nibbles++ % 2 == 0) {
    d->high = nibble;
  } else if (c & 1 && d->length < sizeof(d->text) - 1) {
    d->text[d->length++] = d->high << 4 | nibble;
  }
}

static int write_byte(uint8_t c, void *param) {
  device_t *d = param;
  if (d->count < sizeof(d->sent)) d->sent[d->count++] = c;
  if (d->size && d->first) d->pointer = c;
  d->first = 0;
  if (d->address == 0x27) on_lcd(d, c);
  return 1;
}

static uint8_t read_byte(void *param) {
  device_t *d = param;
  const int size = d->size ? d->size : 1;
  return d->memory[(d->pointer * size + d->position++) % sizeof(d->memory)];
}

static const twi_functions_t functions = {start, write_byte, read_byte, NULL};

static int command(const char *line) {
  unsigned address, number;
  int used = 0;
  uint8_t bytes[64];
  if (sscanf(line, "TWI %x%n", &address, &used) != 1) return 0;
  line += used;
  device_t *d = devices;
  while (d < devices + count && d->address != address) d++;
  if (sscanf(line, " READ %x =%n", &number, &used) == 1) {
    parse_bytes(line + used, d->memory + number * (d->size ? d->size : 1), 16);
  } else if (strncmp(line, " SENT =", 7) == 0) {
    const unsigned n = parse_bytes(line + 7, bytes, sizeof(bytes));
    const int ok = n == d->count && memcmp(bytes, d->sent, n) == 0;
    for (unsigned i = 0; !ok && i < d->count; i++) printf("%02X ", d->sent[i]);
    report(ok, "sent");
    d->count = 0;
  } else if (strncmp(line, " TEXT = ", 8) == 0) {
    report(strcmp(d->text, line + 8) == 0, "text '%s'", d->text);
  } else if (sscanf(line, " %x", &number) == 1) {
    d->address = address;
    d->size = number;
    count++;
    twi_device(address, &functions, d);
  }
  return 1;
}
DEVICE(command)
