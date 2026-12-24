// A BME280 or BMP280.  All numbers are hexadecimal, unless noted otherwise.
//   BME 76 60            address and id: 60 = BME280, 58 = BMP280
//   BME CAL 1            another set of calibration values
//   BME RAW 7EED0 655AC 8000   the next results: temperature, pressure, humidity
//   BME CHECK 2508 100653 5000 2   compares results (decimal) with the floating point
//                        formulas of the datasheet.  Units: 1/100 C, Pa, 1/100 %.  The last
//                        number is the allowed difference of the pressure.
//   BME REG F4 = 25      compares registers
//   BME COUNT 3          the number of finished measurements (decimal)
#include <math.h>
#include <stdlib.h>

#include "simulator.h"

typedef struct {
  int t1, t2, t3, p1, p2, p3, p4, p5, p6, p7, p8, p9, h1, h2, h3, h4, h5, h6;
} calibration_t;

static const calibration_t calibrations[] = {
  // The example of the BMP280 datasheet, with typical values for the humidity
  {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000, 75, 362, 0, 322, 50, 30},
  // h4 and h5 negative, h2 with a high byte
  {28009, 25654, 50, 39145, -10750, 3024, 5667, -120, -7, 15500, -14600, 6000, 0, 366, 5, -300, -17, -30},
};
static calibration_t cal;
static uint8_t registers[256], active_humidity;
static int is_bme280, is_pointer, is_measuring, finished;
static uint8_t pointer;
static double ready_at, updated_at;
static intptr_t resets;  // stops old measurements
static long raw_t = 0x7EED0, raw_p = 0x655AC, raw_h = 0x7000;

static void store(uint8_t address, int value) {
  registers[address] = value;
  registers[address + 1] = value >> 8;
}

static void store_calibration(void) {
  const int *values = &cal.t1;
  for (int i = 0; i < 12; i++) store(0x88 + 2 * i, values[i]);
  if (!is_bme280) return;
  registers[0xA1] = cal.h1;
  store(0xE1, cal.h2);
  registers[0xE3] = cal.h3;
  // E4: h4 bits 11-4, E5: bits 3-0 = h4 bits 3-0, bits 7-4 = h5 bits 3-0, E6: h5 bits 11-4
  registers[0xE4] = cal.h4 >> 4;
  registers[0xE5] = (cal.h4 & 0xF) | (cal.h5 & 0xF) << 4;
  registers[0xE6] = cal.h5 >> 4;
  registers[0xE7] = cal.h6;
}

static void store_result(long t, long p, long h) {
  const long values[] = {p, t};
  for (int i = 0; i < 2; i++) {
    registers[0xF7 + 3 * i] = values[i] >> 12;
    registers[0xF8 + 3 * i] = values[i] >> 4;
    registers[0xF9 + 3 * i] = values[i] << 4;
  }
  if (!is_bme280) return;
  registers[0xFD] = h >> 8;
  registers[0xFE] = h;
}

static void reset(void) {
  memset(registers, 0, sizeof(registers));
  registers[0xD0] = is_bme280 ? 0x60 : 0x58;
  store_result(0x80000, 0x80000, 0x8000);
  active_humidity = is_measuring = 0;
  resets++;
  ready_at = micros() + 2000;
  updated_at = ready_at + 500;
}

static int factor(int oversampling) { return oversampling ? 1 << ((oversampling > 5 ? 5 : oversampling) - 1) : 0; }

static double duration_us(void) {
  const uint8_t control = registers[0xF4];
  const int t = factor(control >> 5), p = factor(control >> 2 & 7), h = factor(active_humidity & 7);
  return 1250 + 2300 * t + (p ? 2300 * p + 575 : 0) + (h ? 2300 * h + 575 : 0);
}

static void finish(void *param);
static void measure(void *param) {
  if ((intptr_t) param != resets || !(registers[0xF4] & 3)) return;
  is_measuring = 1;
  after_us(duration_us(), finish, param);
}

static void finish(void *param) {
  if ((intptr_t) param != resets) return;
  const uint8_t control = registers[0xF4];
  is_measuring = 0;
  finished++;
  store_result(control >> 5 ? raw_t : 0x80000, control >> 2 & 7 ? raw_p : 0x80000,
               active_humidity & 7 ? raw_h : 0x8000);
  if ((control & 3) == 3) {
    static const double pause[] = {500, 62500, 125000, 250000, 500000, 1000000, 10000, 20000};
    after_us(pause[registers[0xF5] >> 5], measure, param);
  } else {
    registers[0xF4] &= ~3;
  }
}

static void start(int is_read, void *param) { (void) param; is_pointer = !is_read; }

static int write_byte(uint8_t c, void *param) {
  (void) param;
  if (micros() < ready_at) return 0;
  if (is_pointer) {
    pointer = c;
    is_pointer = 0;
    return 1;
  }
  is_pointer = 1;  // Several values: every one has its own address.
  switch (pointer) {
    case 0xE0:
      if (c != 0xB6) report(0, "reset with %02X", c);
      reset();
      break;
    case 0xF2:
      if (!is_bme280) report(0, "a BMP280 has no ctrl_hum");
      registers[pointer] = c;
      break;
    case 0xF4:
      if (is_measuring) report(0, "still measuring");
      registers[pointer] = c;
      active_humidity = registers[0xF2];
      if (c & 3) measure((void *) resets);
      break;
    case 0xF5:
      if (registers[0xF4] & 3) report(0, "config might be ignored in normal mode");
      if (c & 2) report(0, "bit 1 of config is reserved");
      if (c & 1) report(0, "this enables 3 wire spi");
      registers[pointer] = c;
      break;
    default:
      report(0, "register %02X can't be written", pointer);
  }
  return 1;
}

static uint8_t read_byte(void *param) {
  (void) param;
  if (micros() < ready_at) {
    report(0, "read while the sensor starts");
    return 0xFF;
  }
  const int is_updating = micros() < updated_at;
  if (is_updating) {
    if (pointer >= 0x88 && pointer < 0xF0 && pointer != 0xD0) report(0, "the calibration isn't ready");
  } else {
    store_calibration();
  }
  registers[0xF3] = is_measuring << 3 | is_updating;
  return registers[pointer++];
}

static const twi_functions_t functions = {start, write_byte, read_byte, NULL};

// The floating point formulas of the datasheet
static double fine;
static double temperature(double raw) {
  const double a = (raw / 16384.0 - cal.t1 / 1024.0) * cal.t2;
  const double b = raw / 131072.0 - cal.t1 / 8192.0;
  fine = a + b * b * cal.t3;
  return fine / 5120.0;
}
static double pressure(double raw) {
  double a = fine / 2.0 - 64000.0;
  double b = a * a * cal.p6 / 32768.0;
  b = b + a * cal.p5 * 2.0;
  b = b / 4.0 + cal.p4 * 65536.0;
  a = (cal.p3 * a * a / 524288.0 + cal.p2 * a) / 524288.0;
  a = (1.0 + a / 32768.0) * cal.p1;
  double p = 1048576.0 - raw;
  p = (p - b / 4096.0) * 6250.0 / a;
  a = cal.p9 * p * p / 2147483648.0;
  b = p * cal.p8 / 32768.0;
  return p + (a + b + cal.p7) / 16.0;
}
static double humidity(double raw) {
  double h = fine - 76800.0;
  h = (raw - (cal.h4 * 64.0 + cal.h5 / 16384.0 * h)) *
      (cal.h2 / 65536.0 * (1.0 + cal.h6 / 67108864.0 * h * (1.0 + cal.h3 / 67108864.0 * h)));
  h = h * (1.0 - cal.h1 * h / 524288.0);
  return h < 0 ? 0 : h > 100 ? 100 : h;
}

static int command(const char *line) {
  unsigned a, b;
  unsigned long t, p, h;
  long result_t, result_p, result_h;
  int used = 0, tolerance, count;
  if (strncmp(line, "BME ", 4) != 0) return 0;
  if (sscanf(line, "BME CAL %u", &a) == 1) {
    cal = calibrations[a];
  } else if (sscanf(line, "BME RAW %lx %lx %lx", &t, &p, &h) == 3) {
    raw_t = t, raw_p = p, raw_h = h;
  } else if (sscanf(line, "BME CHECK %ld %ld %ld %d", &result_t, &result_p, &result_h, &tolerance) == 4) {
    const double et = temperature(raw_t), ep = pressure(raw_p), eh = is_bme280 ? humidity(raw_h) : 0;
    static double max_p, max_h;
    max_p = fmax(max_p, fabs(ep - result_p));
    max_h = fmax(max_h, fabs(eh * 100 - result_h));
    report(fabs(et * 100 - result_t) <= 1, "temperature %.2f", et);
    report(fabs(ep - result_p) <= tolerance, "pressure %.2f, max. difference: %.2f", ep, max_p);
    report(fabs(eh * 100 - result_h) <= 3, "humidity %.3f, max. difference: %.4f", eh, max_h / 100);
  } else if (sscanf(line, "BME REG %x =%n", &a, &used) == 1 && used) {
    uint8_t bytes[16];
    const unsigned n = parse_bytes(line + used, bytes, sizeof(bytes));
    report(n && memcmp(registers + a, bytes, n) == 0, "register: %02X", registers[a]);
  } else if (sscanf(line, "BME COUNT %d", &count) == 1) {
    report(finished == count, "%d measurements", finished);
  } else if (sscanf(line, "BME %x %x", &a, &b) == 2) {
    is_bme280 = b == 0x60;
    cal = calibrations[0];
    reset();
    ready_at = updated_at = 0;
    registers[0xD0] = b;
    twi_device(a, &functions, NULL);
  } else {
    report(0, "unknown command");
  }
  return 1;
}
DEVICE(command)
