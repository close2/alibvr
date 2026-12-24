#include "check.h"
#include "servo.h"

using namespace alibvr;
using namespace alibvr::servo;

typedef Servos<Config{}, PIN_B1, PIN_D4, PIN_D7> S;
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
  S::turn_off();
  check::equal("turned off", PIN_B1::PORT || PIN_D4::PORT || PIN_D7::PORT, false);
  check::end();
}
ALIBVR_IRQS();
