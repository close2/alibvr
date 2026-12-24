#pragma once

#include <stdint.h>

namespace alibvr::internal::clock_select {

  enum class ClockSelect : uint16_t {
    ClockOff = 0,
    Clock1 = 1,
    Clock2 = 2,
    Clock4 = 4,
    Clock8 = 8,
    Clock16 = 16,
    Clock32 = 32,
    Clock64 = 64,
    Clock128 = 128,
    Clock256 = 256,
    Clock1024 = 1024,
    // Not a prescale.  The values only have to be different to all others.
    ClockTFalling = 0xFFFE, // external clock source
    ClockTRising = 0xFFFF   // external clock source
  };

}
