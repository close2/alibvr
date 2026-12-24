// HC-SR04.  Datasheet: a trigger pulse of at least 10 us, then 8 periods of 40 kHz are sent, and
// the echo pin is high until the sound comes back.  Wait 60 ms between two measurements.
//
//   SONAR B1 D3        connects trigger and echo
//   SONAR ECHO 5800    the length of the next pulses in us (0: doesn't answer)
//   SONAR STARTS 2     compares the number of measurements
#include "simulator.h"

// The module actively drives echo high.  For the avr it looks the same as a pull up.
static open_drain_t *echo;
static double rose, last = -1e9, echo_us;
static int starts, is_high;

static void end(void *param) {
  (void) param;
  is_high = 0;
  pull_down(echo, 1);
}
static void begin(void *param) {
  (void) param;
  is_high = 1;
  pull_down(echo, 0);
  after_us(echo_us, end, NULL);
}

static void on_trigger(int value, void *param) {
  (void) param;
  if (value) {
    rose = micros();
    return;
  }
  if (micros() - rose < 10) report(0, "sonar: trigger is only %.1f us long", micros() - rose);
  if (is_high) report(0, "sonar: triggered during a measurement");
  if (rose - last < 60000) report(0, "sonar: pause is only %.0f us", rose - last);
  last = rose;
  starts++;
  if (echo_us > 0) after_us(450, begin, NULL);
}

static void on_echo_output(int is_low, void *param) {
  (void) param;
  if (is_low) report(0, "sonar: the avr uses echo as output");
}

static int command(const char *text) {
  char trigger[4], echo_pin[4];
  int n;
  if (sscanf(text, "SONAR ECHO %lf", &echo_us) == 1) return 1;
  if (sscanf(text, "SONAR STARTS %d", &n) == 1) {
    report(starts == n, "%d", starts);
    return 1;
  }
  if (sscanf(text, "SONAR %2s %2s", trigger, echo_pin) != 2) return 0;
  echo = open_drain(echo_pin, on_echo_output, NULL, 0);
  pull_down(echo, 1);
  on_pin_change(trigger, on_trigger, NULL);
  return 1;
}
DEVICE(command)
