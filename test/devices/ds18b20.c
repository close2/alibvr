// DS18B20 (1-Wire temperature sensors).  All times are from the table "AC electrical
// characteristics" of the datasheet.
//
//   DS18B20 D4 28 11 22 33 44 55 66 = 0191  adds a sensor: address without the checksum, and
//                                           the temperature
//   DS18B20 PARASITE       all sensors get their power from the bus
//   DS18B20 TEMP 0 FF5E    another temperature (for the next measurement)
//   DS18B20 CORRUPT        one wrong bit in the next answer
//   DS18B20 RESTART 0      a sensor was switched off and on
//   DS18B20 REMOVE         all sensors
//   DS18B20 SHORT 1        connects the bus with GND
//   DS18B20 MEASUREMENTS 3 compares the number of finished measurements
#include "simulator.h"

typedef enum { WAIT_FOR_RESET, ROM_COMMAND, MATCH, SEARCH, COMMAND, WRITE_MEMORY, SEND } state_t;

typedef struct {
  uint8_t address[8], memory[9];
  uint16_t temperature;
  state_t state;
  unsigned bit;     // number of the bit in the current state
  uint8_t byte;     // the bits which have been received
  int pulls_down;
} sensor_t;

static sensor_t sensors[4];
static unsigned count;
static open_drain_t *line;
static char pin[4];
static double fell = -1e9, rose = -1e9, previous_fell = -1e9;
static int after_reset, resets, is_parasite, corrupt, is_short, measurements, is_read_slot;
static double busy_until = -1;

static uint8_t crc(const uint8_t *bytes, unsigned n) {  // x^8 + x^5 + x^4 + 1
  uint8_t r = 0;
  for (unsigned i = 0; i < 8 * n; i++) {
    const int bit = (r ^ (bytes[i / 8] >> (i % 8))) & 1;
    r >>= 1;
    if (bit) r ^= 0x8C;
  }
  return r;
}

// Is the bus connected with VCC?
static int is_powered(void) {
  const int port = 0x23 + 3 * (pin[0] - 'B'), mask = 1 << (pin[1] - '0');
  return (avr->data[port + 1] & mask) && (avr->data[port + 2] & mask);
}

static void update(void) {
  int low = is_short;
  for (unsigned i = 0; i < count; i++) low |= sensors[i].pulls_down;
  if (low && is_powered()) report(0, "ds18b20: short circuit");
  pull_down(line, low);
}

static void switch_on(sensor_t *s) {
  static const uint8_t memory[] = {0x50, 0x05, 0x4B, 0x46, 0x7F, 0xFF, 0x0C, 0x10};
  memcpy(s->memory, memory, 8);
  s->state = WAIT_FOR_RESET;
}

static void release(void *param) {
  ((sensor_t *) param)->pulls_down = 0;
  update();
}
static void start_presence(void *param) {
  sensor_t *s = param;
  s->pulls_down = 1;
  update();
  after_us(60, release, s);
}

// Sensors without power need a strong pull up during a measurement.
static void check_power(void *param) {
  (void) param;
  if (busy_until > 0 && !is_powered()) report(0, "ds18b20: no power");
}

static void finish_measurement(void *param) {
  sensor_t *s = param;
  if (is_parasite) check_power(NULL);
  busy_until = -1;
  measurements++;
  const int resolution = s->memory[4] >> 5 & 3;
  // Undefined bits are 1
  const uint16_t value = s->temperature | ((8 >> resolution) - 1);
  s->memory[0] = value;
  s->memory[1] = value >> 8;
}

static void on_command(sensor_t *s, uint8_t c) {
  s->bit = 0;
  s->state = WAIT_FOR_RESET;
  if (c == 0x4E) {
    s->state = WRITE_MEMORY;
  } else if (c == 0xBE) {
    s->memory[8] = crc(s->memory, 8);
    if (corrupt) s->memory[8] ^= 0x10;
    corrupt = 0;
    s->state = SEND;
  } else if (c == 0x44) {
    const double us = 750000.0 / (8 >> (s->memory[4] >> 5 & 3));
    busy_until = micros() + us;
    after_us(us, finish_measurement, s);
    if (is_parasite) after_us(10, check_power, NULL);
  } else {
    report(0, "ds18b20: unknown command %02X", c);
  }
}

static int bit_of(const uint8_t *bytes, unsigned i) { return bytes[i / 8] >> (i % 8) & 1; }

// -1: the sensor listens
static int sends(const sensor_t *s) {
  if (s->state == SEND) return s->bit < 72 ? bit_of(s->memory, s->bit) : 1;
  if (s->state == SEARCH && s->bit % 3 != 2) return bit_of(s->address, s->bit / 3) ^ (s->bit % 3);
  return -1;
}

static void on_bit(sensor_t *s, int bit) {
  if (sends(s) >= 0) {
    if (!bit) report(0, "ds18b20: the avr sends while the sensor does");
    s->bit++;
    return;
  }
  const unsigned number = s->bit++;
  s->byte = s->byte >> 1 | bit << 7;
  const int is_byte = s->bit % 8 == 0;
  switch (s->state) {
    case ROM_COMMAND:
      if (!is_byte) break;
      s->bit = 0;
      if (s->byte == 0xCC) s->state = COMMAND;
      else if (s->byte == 0x55) s->state = MATCH;
      else if (s->byte == 0xF0) s->state = SEARCH;
      else report(0, "ds18b20: unknown rom command %02X", s->byte);
      break;
    case MATCH:
      if (bit != bit_of(s->address, number)) s->state = WAIT_FOR_RESET;
      else if (number == 63) s->state = COMMAND, s->bit = 0;
      break;
    case SEARCH:
      if (bit != bit_of(s->address, number / 3)) s->state = WAIT_FOR_RESET;
      else if (s->bit == 64 * 3) s->state = COMMAND, s->bit = 0;
      break;
    case COMMAND:
      if (is_byte) on_command(s, s->byte);
      break;
    case WRITE_MEMORY:
      if (!is_byte) break;
      // Only bits 5 and 6 of the configuration can be changed.
      s->memory[1 + s->bit / 8] = s->bit == 24 ? (s->byte & 0x60) | 0x1F : s->byte;
      if (s->bit == 24) s->state = WAIT_FOR_RESET;
      break;
    default:
      break;
  }
}

static void on_line(int is_low, void *param) {
  (void) param;
  const double now = micros();
  // The clock of the simulator is only as precise as one instruction.
  const double e = 1e6 / avr->frequency;
  if (is_low) {
    previous_fell = fell;
    fell = now;
    if (is_parasite && busy_until > 0) report(0, "ds18b20: not finished");
    if (after_reset) {
      if (now - rose < 480) report(0, "ds18b20: only %.1f us after a reset", now - rose);
    } else {
      if (now - rose < 1) report(0, "ds18b20: only %.1f us between two bits", now - rose);
      if (now - previous_fell < 61) report(0, "ds18b20: slot is only %.1f us", now - previous_fell);
    }
    is_read_slot = 0;
    for (unsigned i = 0; i < count; i++) {
      if (sends(&sensors[i]) >= 0) is_read_slot = 1;
      if (sends(&sensors[i]) == 0) {
        sensors[i].pulls_down = 1;
        after_us(15, release, &sensors[i]);
      }
    }
    update();
    return;
  }
  rose = now;
  const double low = now - fell;
  after_reset = low >= 480 - e;
  if (after_reset) {
    if (low > 960) report(0, "ds18b20: reset is %.0f us long", low);
    resets++;
    for (unsigned i = 0; i < count; i++) {
      sensors[i].state = ROM_COMMAND;
      sensors[i].bit = 0;
      sensors[i].pulls_down = 0;
      // The shortest and the longest possible delay
      after_us(resets % 2 ? 15 : 60, start_presence, &sensors[i]);
    }
    return;
  }
  const int bit = low < 30;
  if (bit ? low < 1 || low > 15 : low < 60 || low > 120) report(0, "ds18b20: %.1f us low", low);
  for (unsigned i = 0; i < count; i++) on_bit(&sensors[i], bit);
}

static int command(const char *text) {
  unsigned a, t;
  int used;
  if (strncmp(text, "DS18B20 ", 8) != 0) return 0;
  text += 8;
  if (strcmp(text, "PARASITE") == 0) is_parasite = 1;
  else if (strcmp(text, "CORRUPT") == 0) corrupt = 1;
  else if (strcmp(text, "REMOVE") == 0) count = 0;
  else if (sscanf(text, "TEMP %u %x", &a, &t) == 2) sensors[a].temperature = t;
  else if (sscanf(text, "RESTART %u", &a) == 1) switch_on(&sensors[a]);
  else if (sscanf(text, "MEASUREMENTS %u", &a) == 1) report((int) a == measurements, "%d", measurements);
  else if (sscanf(text, "SHORT %u", &a) == 1) is_short = a, update();
  else if (sscanf(text, "%2s%n", pin, &used) == 1) {
    // A parasite sensor accepts VCC on the bus.  Everything else is checked by the driver
    // of the line.
    if (!line) line = open_drain(pin, on_line, NULL, is_parasite);
    sensor_t *s = &sensors[count++];
    parse_bytes(text + used, s->address, 7);
    s->address[7] = crc(s->address, 7);
    sscanf(strchr(text, '=') + 1, "%x", &t);
    s->temperature = t;
    switch_on(s);
  }
  return 1;
}
DEVICE(command)
