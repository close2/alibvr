// Tests the functions of simulator.h, which all devices use.
#include "simulator.h"

static open_drain_t *line;
static double fell;
static void release(void *param) { (void) param; pull_down(line, 0); }
static void answer(void *param) {
  (void) param;
  pull_down(line, 1);
  after_us(300, release, NULL);
}
// Answers 100 us after the avr has released the line.
static void on_line(int is_low, void *param) {
  (void) param;
  if (is_low) {
    fell = micros();
  } else {
    report(micros() - fell > 400 && micros() - fell < 800, "low for %.0f us", micros() - fell);
    after_us(100, answer, NULL);
  }
}

static uint8_t previous[2];
static int selections;
static void on_select(int is_selected, void *param) { (void) param; selections += is_selected; }
static int on_byte(uint8_t c, void *param) {
  uint8_t *p = param;
  const uint8_t reply = *p;
  *p = c;
  return reply;
}

static uint8_t registers[4], number;
static int is_number;
static void start(int is_read, void *param) { (void) param; is_number = !is_read; }
static int write_(uint8_t c, void *param) {
  (void) param;
  if (is_number) number = c;
  else registers[number++ % 4] = c;
  is_number = 0;
  return number < 0x80;
}
static uint8_t read_(void *param) { (void) param; return registers[number++ % 4]; }
static const twi_functions_t functions = {.start = start, .write = write_, .read = read_};

static int command(const char *text) {
  if (strcmp(text, "CONNECT") == 0) {
    line = open_drain("D4", on_line, NULL, 0);
    previous[0] = 0x11;
    previous[1] = 0x22;
    spi_device("B1", on_select, on_byte, &previous[0]);
    spi_device("B2", NULL, on_byte, &previous[1]);
    twi_device(0x20, &functions, NULL);
    return 1;
  }
  if (strcmp(text, "SELECTIONS 2") == 0) {
    report(selections == 2, "selections: %d", selections);
    return 1;
  }
  return 0;
}
DEVICE(command)
