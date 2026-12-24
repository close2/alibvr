#pragma once

#include <avr/io.h>
#include <util/atomic.h>

#include "config.h"

/**
 * @file
 *
 * @brief The register PRR turns parts of the avr off, to save power.
 *
 * It is shared by all drivers.  Changing it needs several instructions, and an irq handler might
 * do the same at the same time.
 **/

namespace alibvr::internal {
  /// @brief Turns parts of the avr on.  `bits` are for instance `_BV(PRADC)`.
  inline void turn_on_power(uint8_t bits) {
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) PRR &= ~bits;
  }

  /// @brief Turns parts of the avr off.  Their registers can't be used any longer.
  inline void turn_off_power(uint8_t bits) {
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) PRR |= bits;
  }
}
