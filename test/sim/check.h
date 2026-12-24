#pragma once
// Minimal test helpers.  Prints to the uart, which simavr shows on stdout.
// Uses registers directly: the tests must not depend on the tested code.
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <stdio.h>

namespace check {
  inline int put(char c, FILE*) {
    while (!(UCSR0A & _BV(UDRE0)));
    UDR0 = c;
    return 0;
  }
  inline void begin() {
    static FILE out;
    UBRR0L = 0;
    UCSR0B = _BV(TXEN0);
    out.put = put;
    out.flags = _FDEV_SETUP_WRITE;
    stdout = &out;
  }
  // Sleeping without irqs stops simavr.
  [[noreturn]] inline void end() {
    puts("END");
    for (uint16_t i = 0; i < 20000; i++) asm volatile("");
    cli();
    sleep_enable();
    for (;;) sleep_cpu();
  }
  inline void equal(const char* name, uint32_t value, uint32_t expected) {
    if (value == expected) printf("ok   %s\n", name);
    else printf("FAIL %s: %lu, expected %lu\n", name, value, expected);
  }
}
