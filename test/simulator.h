// Functions for simulated devices in test/devices/*.c
//
// A device is connected by a command, which the test program prints:
//
//   static int command(const char *line) {
//     char pin[4];
//     if (sscanf(line, "SONAR %2s", pin) != 1) return 0;  // not for us
//     ...
//     return 1;
//   }
//   DEVICE(command)
//
// Commands are executed before the program continues.  Every test is its own process:
// devices can store everything in static variables.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <simavr/sim_avr.h>

extern avr_t *avr;

#define DEVICE(command) \
  __attribute__((constructor)) static void add_device_(void) { add_command(command); }
void add_command(int (*command)(const char *line));

// Prints "ok   ..." or "FAIL ...".  Every FAIL is an error of the test.
void report(int ok, const char *format, ...) __attribute__((format(printf, 2, 3)));

// "3A 0D" -> bytes.  Returns the number of bytes.
unsigned parse_bytes(const char *text, uint8_t *bytes, unsigned max);

// ---- time
double micros(void);
// Executes f once.
void after_us(double us, void (*f)(void *), void *param);

// ---- pins.  Names are "B0" - "D7".
avr_irq_t *pin_irq(const char *name);
// Changes an input.
void set_pin(const char *name, int value);
// f is executed if the level changes.  (Not for open drain lines.)
void on_pin_change(const char *name, void (*f)(int value, void *param), void *param);

// ---- a line with a pull up resistor, which both sides may only connect with GND.
// f is executed if the avr starts (is_low == 1) or stops (0) to pull it down.
// The avr reads a 0 if at least one side pulls it down.  An avr which actively
// drives the line high is reported as error, unless allow_high is set.
typedef struct open_drain_t open_drain_t;
open_drain_t *open_drain(const char *pin, void (*f)(int is_low, void *param), void *param,
                         int allow_high);
void pull_down(open_drain_t *line, int is_low);

// ---- spi.  select is the slave select pin (active low), or NULL if the device
// receives everything.  on_select may be NULL.  on_byte returns the byte which is sent at
// the same time (don't use the received byte for the reply, the device can't know it yet),
// or -1 if the device doesn't use MISO.
void spi_device(const char *select, void (*on_select)(int is_selected, void *param),
                int (*on_byte)(uint8_t received, void *param), void *param);

// ---- twi.  The address has 7 bits.
typedef struct {
  void (*start)(int is_read, void *param);  // may be NULL
  int (*write)(uint8_t c, void *param);     // returns 1 (ack) or 0 (nack)
  uint8_t (*read)(void *param);
  void (*stop)(void *param);                // may be NULL
} twi_functions_t;
void twi_device(uint8_t address, const twi_functions_t *functions, void *param);
