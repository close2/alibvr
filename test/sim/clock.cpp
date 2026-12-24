#include "check.h"
#include "clock.h"

using namespace alibvr::clock;

// Compile time results can be tested without simulating anything.
#if F_CPU == 8000000
static_assert(ms_to_units<1000>() == 125000);
static_assert(us_to_units<8>() == 1);
static_assert(units_to_ms<125>() == 1);
static_assert(units_to_us<1>() == 8);
#elif F_CPU == 1000000
static_assert(ms_to_units<1000>() == 15625);
static_assert(units_to_us<1>() == 64);
#endif
static_assert(units_to_ms<0xFFFFFFFF>() == uint64_t(0xFFFFFFFF) * 64000 / F_CPU);
static_assert(!duration_passed<uint8_t>(250, 4, 10));
static_assert(duration_passed<uint8_t>(250, 4, 9));
static_assert(duration_passed<uint16_t>(0xFFF0, 0x10, 0x1Fu));
static_assert(clock_reached<uint8_t>(20, 10, 15));    // (1)
static_assert(clock_reached<uint8_t>(20, 200, 15));   // (2)
static_assert(clock_reached<uint8_t>(20, 200, 210));  // (3)
static_assert(!clock_reached<uint8_t>(20, 10, 30));
static_assert(!clock_reached<uint8_t>(220, 200, 10));

#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

int main() {
  check::begin();
  volatile uint16_t ms = 1000;
  check::equal("runtime ms_to_units is exact", ms_to_units(uint16_t(ms)), ms_to_units<1000>());
  volatile uint32_t us = 3000000;
  check::equal("runtime us_to_units, 32bit", us_to_units(uint32_t(us)), us_to_units<3000000>());

  // Overflow while irqs are disabled
  cli();
  TCNT0 = 250; TIFR0 = _BV(TOV0);
  const uint16_t before = Clock;
  while (!(TIFR0 & _BV(TOV0)));
  const uint16_t after = Clock;
  const uint32_t after32 = Clock;
  sei();
  check::equal("no jump backwards with disabled irqs", uint16_t(after - before) < 20, true);
  check::equal("the same for uint32_t", uint32_t(after32 - before) < 20, true);

  // The overflow is lost after 256 units, not earlier.
  cli();
  TCNT0 = 250; TIFR0 = _BV(TOV0);
  const uint16_t start = Clock;
  while (!(TIFR0 & _BV(TOV0)));
  bool is_correct = true;
  uint16_t passed;
  while ((passed = uint16_t(Clock) - start) < 250) if (passed < 5) is_correct = false;
  sei();
  check::equal("irqs are disabled for almost 256 units", is_correct, true);

  // Must never decrease, no matter when the irq occurs.
  bool monotonic = true;
  uint32_t previous = Clock;
  while (previous < 3000) {
    const uint32_t current = Clock;
    if (current < previous || current - previous > 50) monotonic = false;
    previous = current;
  }
  check::equal("never decreases", monotonic, true);

  // The carry must reach all bytes
  cli();
  for (uint8_t i = 0; i < 6; i++) _overflows[i] = 0xFF;
  _overflows[6] = 0;
  TCNT0 = 0xF0; TIFR0 = _BV(TOV0);
  sei();
  while (TCNT0 > 0x80);
  const uint64_t all = Clock;
  check::equal("carry: high", all >> 32, 0x1000000);
  check::equal("carry: low", uint32_t(all) < 0x80, true);
  check::end();
}
ALIBVR_IRQS();
