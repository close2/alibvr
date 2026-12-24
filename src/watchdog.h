#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/wdt.h>
#include <util/atomic.h>

#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief The watchdog restarts the avr if your program hangs.
 *
 * @snippet{trimleft} example_watchdog.cpp watchdog_ex
 *
 * After such a restart the watchdog is still running, with the shortest timeout.
 * Including this file is enough to turn it off before `main`, and to remember why
 * the avr was restarted.  (Stored in the register GPIOR2, don't use it for something
 * else.)
 **/

/**
 * @brief Watchdog related code is in this namespace.
 **/
namespace alibvr::watchdog {

  /// @brief The precision is about 10%.
  // [watchdog_timeout]
  enum class Timeout : uint8_t {
    Ms16, Ms32, Ms64, Ms125, Ms250, Ms500, S1, S2, S4, S8
  };
  // [watchdog_timeout]

  /// @brief Why has the avr been started?  More than one may be true.
  // [reset_cause]
  struct ResetCause {
    bool power_on;
    bool external;   // The reset pin
    bool brown_out;  // The voltage was too low
    bool watchdog;
  };
  // [reset_cause]

  /// @brief Part of the startup code:  isn't called and must not return.
  ///
  /// The startup code sets all variables to 0 afterwards.  GPIOR2 is a register
  /// without any function, and keeps its value.
  [[gnu::naked, gnu::used, gnu::section(".init3")]] inline void _init() {
    GPIOR2 = MCUSR;
    MCUSR = 0;  // Otherwise the watchdog can't be turned off.
    wdt_disable();
  }

  /// @brief Some boot loaders delete this information.  In this case everything
  /// is false.
  [[nodiscard]] inline ResetCause reset_cause() {
    const uint8_t c = GPIOR2;
    return {bool(c & _BV(PORF)), bool(c & _BV(EXTRF)), bool(c & _BV(BORF)), bool(c & _BV(WDRF))};
  }

  /// @brief Restarts the avr if reset() isn't called in time.
  [[gnu::always_inline]] inline void enable(Timeout timeout) {
    wdt_enable(static_cast<uint8_t>(timeout));
  }

  /// @brief The program still works.
  inline void reset() { wdt_reset(); }

  inline void disable() { wdt_disable(); }

  /// @brief Restarts the avr.
  [[noreturn]] inline void restart() {
    cli();
    enable(Timeout::Ms16);
    for (;;);
  }
}
