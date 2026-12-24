#include "check.h"
#include "servo.h"

using namespace alibvr;

typedef servo::Servos<{.period_us = 5000, .min_us = 900, .max_us = 2100}, PIN_C2, PIN_B4> S;
ALIBVR_SERVOS(S);

void wait_periods(uint8_t count) { while (count--) __builtin_avr_delay_cycles(F_CPU / 200); }

int main() {
  check::begin();
  S::init();
  S::set<PIN_C2>(1);
  S::set<PIN_B4>(3000);
  wait_periods(4);
  puts("HIGH C2 900");
  puts("HIGH B4 2100");
  puts("PERIOD C2 5000");
  puts("PERIOD B4 5000");
  S::set(0, 1234);
  wait_periods(3);
  puts("HIGH C2 1234");
  check::end();
}
ALIBVR_IRQS();
