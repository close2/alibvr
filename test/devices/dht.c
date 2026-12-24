// DHT22 (AM2302) and DHT11.  Datasheet:
// - The avr pulls the line down: DHT22 at least 1 ms (0.8 - 20), DHT11 at least 18 ms
// - The sensor waits 20 - 40 us (up to 200), then: 80 us low, 80 us high
// - Every bit: 48 - 55 us low, 22 - 30 (0) or 68 - 75 (1) us high.  50 us low at the end.
//
//   DHT22 D4 028C 015F EE   connects a sensor: humidity, temperature and checksum
//   DHT11 D4 2A00 1505 44   the same
//   DHT MUTE 1              doesn't answer
//   DHT LENGTH 20           only sends 20 bits
//   DHT READS 3             compares the number of answers
#include "simulator.h"

static open_drain_t *line;
static uint8_t bytes[5];
static int min_start, max_start, mute, length = 40, reads;
static double fell;
static int step = -1;  // -1: nothing is sent

// The shortest and the longest times are mixed.
static double pick(double shortest, double longest) {
  static unsigned random = 1;
  random = random * 1103515245 + 12345;
  return (random >> 16) & 1 ? shortest : longest;
}

static void next(void *param) {
  (void) param;
  const int is_low = step % 2 == 0;
  const int bit = step / 2 - 1;
  pull_down(line, is_low);
  if (bit == length) {  // The end
    if (is_low) after_us(50, next, NULL), step++;
    else step = -1, reads++;
    return;
  }
  double us = 80;
  if (bit >= 0) us = is_low ? pick(48, 55) : bytes[bit / 8] >> (7 - bit % 8) & 1 ? pick(68, 75) : pick(22, 30);
  step++;
  after_us(us, next, NULL);
}

static void on_line(int is_low, void *param) {
  (void) param;
  if (step >= 0) report(0, "dht: the avr disturbs the sensor");
  if (is_low) {
    fell = micros();
    return;
  }
  const double us = micros() - fell;
  if (us < min_start || us > max_start) report(0, "dht: start is %.0f us long", us);
  if (mute) return;
  step = 0;
  after_us(reads % 3 == 2 ? 200 : pick(20, 40), next, NULL);
}

static int command(const char *text) {
  unsigned type, humidity, temperature, checksum;
  char pin[4];
  if (sscanf(text, "DHT%u %2s %x %x %x", &type, pin, &humidity, &temperature, &checksum) == 5) {
    if (!line) line = open_drain(pin, on_line, NULL, 0);
    min_start = type == 22 ? 1000 : 18000;
    max_start = type == 22 ? 20000 : 30000;
    bytes[0] = humidity >> 8;
    bytes[1] = humidity;
    bytes[2] = temperature >> 8;
    bytes[3] = temperature;
    bytes[4] = checksum;
    length = 40;
    return 1;
  }
  if (sscanf(text, "DHT MUTE %d", &mute) == 1) return 1;
  if (sscanf(text, "DHT LENGTH %d", &length) == 1) return 1;
  if (sscanf(text, "DHT READS %d", &min_start) == 1) {
    report(reads == min_start, "%d", reads);
    return 1;
  }
  return 0;
}
DEVICE(command)
