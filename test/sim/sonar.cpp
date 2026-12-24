#include "check.h"
#include "sonar.h"

using namespace alibvr;
using namespace alibvr::sonar;

typedef Sonar<{.trigger = PIN_B1(), .echo = PIN_D3()}> S;
ALIBVR_SONAR(S);
#if F_CPU == 8000000
static_assert(S::resolution == 2);  // 8 us are 1.4 mm
#endif

void wait_ms(uint16_t ms) { while (ms--) __builtin_avr_delay_cycles(F_CPU / 1000); }

// Returns the distance, 0 if there is none, or 9999 if it needs too much time.
uint16_t measure() {
  wait_ms(65);
  if (!S::start()) return 9998;
  for (uint8_t i = 0; i < 50; i++) {
    if (S::is_finished()) return S::read().value_or(0);
    wait_ms(1);
  }
  return 9999;
}

// The irq handler is delayed for a few us
void check_distance(const char* name, uint16_t expected) {
  const uint16_t distance = measure();
  const int16_t difference = distance - expected;
  const int16_t tolerance = 2 * S::resolution;
  if (difference < -tolerance || difference > tolerance) check::equal(name, distance, expected);
  else printf("ok   %s: %u\n", name, distance);
}

int main() {
  check::begin();
  puts("SONAR B1 D3");
  puts("SONAR ECHO 5831");
  S::init();
  check::equal("idle", S::status() == Status::Idle, true);
  check::equal("no result", S::read().has_value(), false);
  // Printing needs too much time.
  const bool first = S::start();
  const Status directly_after = S::status();
  const bool second = S::start();
  wait_ms(3);
  const Status later = S::status();
  const bool has_result = S::read().has_value();
  wait_ms(5);
  check::equal("start", first, true);
  check::equal("waiting", directly_after == Status::Waiting, true);
  check::equal("already started", second, false);
  check::equal("measuring", later == Status::Measuring, true);
  check::equal("no result yet", has_result, false);
  check::equal("finished", S::status() == Status::Ok, true);
  check_distance("1 m", 1000);
  puts("SONAR ECHO 117");
  check_distance("2 cm", 20);
  puts("SONAR ECHO 23000");
  check_distance("3.94 m", 3944);
  puts("SONAR STARTS 4");

  // Nothing is close enough: the module stops after 38 ms
  puts("SONAR ECHO 38000");
  check::equal("too far away", measure(), 0);
  check::equal("status", S::status() == Status::NoEcho, true);
  // Some modules wait much longer
  puts("SONAR ECHO 200000");
  check::equal("no echo", measure(), 0);
  wait_ms(65);
  check::equal("still high", S::start(), false);
  wait_ms(150);
  check::equal("still no echo", S::status() == Status::NoEcho, true);
  puts("SONAR ECHO 5831");
  check_distance("works again", 1000);
  check::equal("the result doesn't change", S::read().has_value(), true);
  puts("SONAR ECHO 0");
  check::equal("no module", measure(), 0);
  S::turn_off();
  check::equal("turned off", S::status() == Status::Idle, true);
  check::end();
}
ALIBVR_IRQS();
