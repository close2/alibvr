#include "check.h"
#include "servo.h"

using namespace alibvr;
using namespace alibvr::servo;

typedef Servos<{}, PIN_B1, PIN_D4, PIN_D7> S;
ALIBVR_SERVOS(S);

void wait_periods(uint8_t count) {
  while (count--) for (uint32_t i = 0; i < F_CPU / 200; i++) asm volatile("nop");  // > 20 ms
}

// The simulator compares the length of the pulses
int main() {
  check::begin();
  S::init();
  wait_periods(3);
  check::equal("no pulse", PIN_B1::PORT || PIN_D4::PORT || PIN_D7::PORT, false);
  S::set<PIN_B1>(1500);
  S::set<PIN_D7>(1000);
  wait_periods(4);
  puts("HIGH B1 1500");
  puts("PERIOD B1 20000");
  puts("HIGH D7 1000");
  puts("HIGH D4 0");
  S::set<PIN_D4>(9999);
  S::set<PIN_B1>(1);
  wait_periods(4);
  puts("HIGH D4 2400");
  puts("HIGH D7 1000");
  puts("PERIOD D7 20000");
  puts("HIGH B1 500");
  S::set(2, 0);
  S::set(3, 1000);  // doesn't exist
  S::set<PIN_B1>(2000);
  wait_periods(4);
  puts("HIGH B1 2000");
  puts("PERIOD B1 20000");
  puts("HIGH D7 1000");  // the last one, before it was turned off
  puts("CHANGES D7 1 1000");
  wait_periods(3);
  puts("CHANGES D7 0 0");

  // Irqs are disabled for the time of more than one pulse.
  S::set<PIN_D7>(1000);
  wait_periods(2);
  for (uint8_t i = 0; i < 5; i++) {
    while (PIN_B1::PORT);
    while (!PIN_B1::PORT);
    cli();
    __builtin_avr_delay_cycles(F_CPU / 1000 * 8);
    sei();
    while (PIN_B1::PORT || PIN_D4::PORT || PIN_D7::PORT);
    __builtin_avr_delay_cycles(F_CPU / 1000);
    puts("HIGH D4 2400");  // The one after the delayed pulse
    puts("HIGH D7 1000");
  }
  // Longer than the period
  cli();
  __builtin_avr_delay_cycles(F_CPU / 1000 * 27);
  sei();
  wait_periods(3);
  puts("HIGH B1 2000");
  puts("HIGH D4 2400");
  puts("HIGH D7 1000");
  puts("PERIOD D7 20000");

  S::turn_off();
  puts("CHANGES B1 1 1000");
  wait_periods(3);
  puts("CHANGES B1 0 0");
  check::equal("turned off", PIN_B1::PORT || PIN_D4::PORT || PIN_D7::PORT, false);
  check::end();
}
ALIBVR_IRQS();
