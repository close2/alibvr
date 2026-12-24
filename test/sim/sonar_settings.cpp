// DEVICES: sonar
#include "check.h"
#include "sonar.h"

using namespace alibvr;

typedef sonar::Sonar<{.trigger = PIN_B1(), .echo = PIN_D3(), .max_distance = 1000, .pause_ms = 80,
                      .speed_of_sound = 331}> S;
ALIBVR_SONAR(S);

void wait_ms(uint16_t ms) { while (ms--) __builtin_avr_delay_cycles(F_CPU / 1000); }

int main() {
  check::begin();
  puts("SONAR B1 D3");
  puts("SONAR ECHO 5831");
  S::init();
  wait_ms(85);
  check::equal("start", S::start(), true);
  wait_ms(70);
  const int16_t difference = S::read().value_or(0) - 965;  // cold air: 1 m would be 6042 us
  constexpr int16_t tolerance = 2 * S::resolution;
  check::equal("speed of sound", difference <= tolerance && difference >= -tolerance, true);
  check::equal("70 ms aren't enough", S::start(), false);
  wait_ms(15);
  puts("SONAR ECHO 7000");
  check::equal("start again", S::start(), true);
  wait_ms(15);
  check::equal("1.16 m is too far", S::status() == sonar::Status::NoEcho, true);
  check::end();
}
ALIBVR_IRQS();
