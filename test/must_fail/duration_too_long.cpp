// EXPECT: this duration is too long for the type of previous_clock
#include "clock.h"
using namespace alibvr::clock;
int main() {
  const uint16_t start = Clock;
  while (!duration_passed(start, ms_to_units<1000>()));  // needs uint32_t
}
