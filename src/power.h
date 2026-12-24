#pragma once

#include <stdint.h>
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <avr/wdt.h>

#include "irqs.h"
#include "watchdog.h"
#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Power down: the avr needs less than 1 µA (6 µA with the watchdog).
 *
 * @snippet{trimleft} example_power.cpp power_ex
 *
 * Everything is stopped, including the system clock, all timers and the uart.
 * Only those irqs wake the avr: pin changes, external irqs with Edge::Low, the
 * address of a twi::Slave and the watchdog.
 *
 * If you only want to save some power use ALIBVR_SLEEP_IF_IDLE.
 **/

/**
 * @brief Power related code is in this namespace.
 **/
namespace alibvr::power {

  inline constinit volatile bool _watchdog_irq = false;
  inline void _on_watchdog() { _watchdog_irq = true; }
}

ALIBVR_IRQ_TASK(WDT, alibvr::power::_on_watchdog);

namespace alibvr::power {

  /**
   * @brief Sleeps until is_finished returns true.  It is tested after every irq.
   *
   * If the adc is just busy, its conversion is lost.
   *
   * is_finished is called with disabled irqs.  An irq can't be missed, even if it
   * occurs just before the avr goes to sleep.  Global irqs are enabled
   * afterwards.
   **/
  inline void power_down_until(auto is_finished) {
    const uint8_t adc = ADCSRA;
    ADCSRA = 0;  // The adc would need 100 times more power than everything else.
    set_sleep_mode(SLEEP_MODE_PWR_DOWN);
    for (;;) {
      cli();
      if (is_finished()) break;
      sleep_enable();
#     ifdef BODS
        sleep_bod_disable();  // Only possible with the 328P
#     endif
      sei();  // The next instruction is always executed before an irq.
      sleep_cpu();
      sleep_disable();
    }
    // Writing 1 to ADIF would delete a result which hasn't been handled yet, and
    // writing 1 to ADSC would start another conversion.
    ADCSRA = adc & ~(_BV(ADIF) | _BV(ADSC));
    sei();
  }

  /**
   * @brief Sleeps for some time.  Other irqs don't end the pause.
   *
   * Uses the watchdog.  If it is enabled, its settings are restored afterwards.
   *
   * The system clock stands still.  Tasks are executed later than expected.
   *
   * Doesn't work if the fuse WDTON is programmed:  the watchdog then always restarts the
   * avr.
   *
   * @param timeout The duration.  The precision is about 10%.
   **/
  inline void power_down_for(alibvr::watchdog::Timeout timeout) {
    const uint8_t t = static_cast<uint8_t>(timeout);
    const uint8_t previous = WDTCSR;
    // Changing the watchdog must be finished in 4 cycles.
    const auto change = [](uint8_t value) {
      const uint8_t sreg = SREG;
      cli();
      wdt_reset();
      WDTCSR = _BV(WDCE) | _BV(WDE);
      WDTCSR = value;
      SREG = sreg;
    };
    _watchdog_irq = false;
    change(_BV(WDIF) | _BV(WDIE) | (t & 8 ? _BV(WDP3) : 0) | (t & 7));
    power_down_until([] { return bool(_watchdog_irq); });
    change(previous & ~_BV(WDIF));
  }
}
