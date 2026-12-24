#include <util/delay.h>

#include "clock.h"
#include "ports.h"

using namespace alibvr::clock;

typedef PIN_C2 Led;
typedef PIN_C3 WarnLed;
typedef PIN_D3 Led1;
typedef PIN_D4 Led2;

int main(void) {
  Led::DDR = alibvr::ports::DataDirection::Output;   // Put Led pin into output mode.
  WarnLed::DDR = alibvr::ports::DataDirection::Output;
  Led1::DDR = alibvr::ports::DataDirection::Output;
  Led2::DDR = alibvr::ports::DataDirection::Output;
  
  {
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    uint16_t prev = Clock;
    _delay_ms(2);

    uint16_t current = Clock;
    uint16_t diff = current - prev;
    // Try to avoid the following line.
    uint8_t shouldBe2 = units_to_ms(diff);
  
    // Try not to use units_to_ms for variable values.
    // If possible convert a const value:
    uint16_t expected = ms_to_units<2>();
#   pragma GCC diagnostic pop
  
    // make gcc happy
    if (shouldBe2 != 2) {
      Led::PORT = 1;
    }
    if (uint8_t(diff - expected) > 5) {  // Reading the clock needs time too.
      Led::PORT = 1;
    }
  }
  
  
  // [clock_basic]
  uint32_t previous = Clock;
  while (!duration_passed(previous, ms_to_units<5000>()));
  // [clock_basic]
  
  // don't give the compiler a chance to optimize this away.
  uint8_t userMs = 8 + Led::PIN;
  uint8_t userUs = 8 + WarnLed::PIN;
  
  // [clock_conversion]
  // If the type is too small the compiler will warn us.
  const uint16_t durationInUnits = ms_to_units<200>();
  const uint8_t duration2InUnits = us_to_units<900>();
  const uint8_t durationConvToMs = units_to_ms<50>();
  const uint32_t durationConvToUs = units_to_us<10000>();
  
  uint16_t clockStart = Clock;
  // Do something we want to measure.
  uint16_t clockEnd = Clock;
  uint16_t measured = clockEnd - clockStart;
  
  #pragma GCC diagnostic push
  #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
  uint16_t measuredTimeInMs = units_to_ms(measured);
  uint32_t measuredTimeInUs = units_to_us(measured);
  
  // userMs and userUs might come from rs232.
  // If code size and calculation speed doesn't matter to you
  // using the deprecated function is perfectly fine.
  uint32_t userMsToUnits = ms_to_units(userMs); // userMs might come from rs232
  uint32_t userUsToUnits = us_to_units(userUs); // userUs might come from rs232
  #pragma GCC diagnostic pop
  // [clock_conversion]
  
  static_assert(duration2InUnits < durationInUnits, "900 us should be shorter than 200 ms");
  static_assert(durationConvToMs < durationConvToUs, "10000 units in µs must be > than 50 units in ms");
  if (measuredTimeInMs > 3) {
    // Operation took longer than 3 ms.
    Led::PORT = 1;
  }
  if (measuredTimeInUs - measuredTimeInMs * uint32_t(1000) > 1000) {
    // The calculated difference is bigger than 1ms.
    WarnLed::PORT = 1;
  }
  
  // Wait the user entered ms:
  previous = Clock;
  while(!duration_passed(previous, userMsToUnits));
  // Wait the user entered us:
  previous = Clock;
  while(!duration_passed(previous, userUsToUnits));
  
  // [clock_reached1]
  uint32_t target_clock = now<uint32_t>() + ms_to_units<1000>();
  while (!clock_reached(target_clock)) {}
  // [clock_reached1]
  
  // [clock_reached2]
  uint32_t previous_clock = Clock;
  uint32_t next_clock = previous_clock + ms_to_units<3000>();
  while (!clock_reached(now<uint32_t>(), previous_clock, next_clock)) {}
  // [clock_reached2]
  
  // [clock_duration]
  previous = Clock;
  while (!duration_passed(previous, ms_to_units<5000>()));
  
  // The simpler version above is equivalent to
  // duration_passed(previous, now<uint32_t>(), ...);
  
  previous = Clock;
  for (;;) {
    uint32_t current = Clock;
    if (duration_passed(previous, current, ms_to_units<150>())) Led1::PORT = 1;
    if (duration_passed(previous, current, ms_to_units<220>())) Led2::PORT = 1;
    if (duration_passed(previous, current, ms_to_units<270>())) {
      Led1::PORT = 0;   // Led1 has been on for 270-150 = 120ms
      Led2::PORT = 0;   // Led2 has been on for 270-220 =  50ms
      // Start again: Led1 will turn on again in 150ms; Led2 in 220ms.
      previous = Clock;
    }
  }
  // [clock_duration]
  
  return 0;
}

ALIBVR_IRQS();
