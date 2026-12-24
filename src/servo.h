#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

#include "irqs.h"
#include "ports.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"
#include "internal/power_reduction.h"


/**
 * @file
 *
 * @brief Controls up to 8 servos with Timer1.
 *
 * @snippet{trimleft} example_servo.cpp servo_ex
 *
 * The pins are switched by an irq handler, one after the other:
 *
 * ```
 * servo 1  ▁▁▔▔▔▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▔▔▔▁▁▁▁▁▁
 * servo 2  ▁▁▁▁▁▔▔▔▔▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▔▔▔▔▁▁
 *            |←       20 ms     →|
 * ```
 *
 * Other irq handlers delay the pulses for a few µs.  If this is a problem and two
 * servos are enough, use timers.h: there the pins are switched by the hardware.
 **/


/**
 * @brief Servo related code is in this namespace.
 **/
namespace alibvr::servo {

  // [servo_config]
  struct Config {
    /// @brief The time between two pulses of the same servo.
    uint16_t period_us = 20000;
    /// @brief Shorter and longer pulses are not possible.  All pulses together must
    /// fit into the period.
    uint16_t min_us = 500;
    uint16_t max_us = 2400;
  };
  // [servo_config]

  /**
   * @brief All servos.  Has only static functions.
   *
   * Must be registered with ALIBVR_SERVOS.  Timer1 can't be used for anything
   * else.
   *
   * @tparam config The settings.  See Config.
   * @tparam Pins The pins of the servos.
   **/
  template <Config config, alibvr::ports::IsPin... Pins>
  class Servos {
    static constexpr uint8_t count = sizeof...(Pins);
    static_assert(count > 0, "Add at least one pin.");
    static_assert(config.min_us >= 200 && config.min_us < config.max_us,
                  "min_us must be at least 200, and smaller than max_us.");
    static_assert(uint32_t(config.max_us) * count + 200 <= config.period_us,
                  "All pulses together don't fit into the period.  Use fewer servos, a smaller "
                  "max_us or a longer period_us.");

    /// @brief 1 has the best resolution, but the period must fit into 16 bits.
    static constexpr uint8_t prescale = uint64_t(config.period_us) * F_CPU / 1000000 <= 0xFFFF ? 1 : 8;
    static constexpr uint64_t period = uint64_t(config.period_us) * F_CPU / 1000000 / prescale;
    static_assert(period <= 0xFFFF, "The period is too long.");

    static constexpr uint16_t to_ticks(uint16_t us) {
      if constexpr (F_CPU % (1000000ul * prescale) == 0) return us * uint16_t(F_CPU / 1000000 / prescale);
      else return us * uint32_t(F_CPU / 1000 / prescale) / 1000;
    }

    /// @brief The length of the pulses.  0 if there is none.
    static inline constinit volatile uint16_t ticks[count] = {};
    /// @brief The servo with the current pulse.  count if there is none.
    static inline constinit uint8_t current = count;
    static inline constinit uint16_t start = 0;

    static void set_pin(uint8_t number, bool value) {
      uint8_t i = 0;
      ((i++ == number ? void(Pins::PORT = value) : void()), ...);
    }

    template <typename Pin>
    static consteval uint8_t number() {
      uint8_t result = count;
      uint8_t i = 0;
      ((std::is_same_v<Pin, Pins> ? void(result = i++) : void(i++)), ...);
      return result;
    }

    /// @brief Until the irq handler has read the time.  In ticks.
    static constexpr uint16_t normal_delay = to_ticks(10) + 100 / prescale;

    static void next_pulse() {
      uint8_t number = current;
      uint16_t now = OCR1A;
      // The planned time is more precise than the counter.  But if irqs were disabled for too
      // long, the next pulse would be too short, or its end would already be in the past.
      if (uint16_t(TCNT1 - now) > normal_delay) now = TCNT1;
      if (number == count) {
        start = now;
        number = 0;
      } else {
        set_pin(number, false);
        number++;
      }
      while (number < count && ticks[number] == 0) number++;
      current = number;
      if (number == count) {
        // All pulses together might have needed too much time.
        const uint16_t passed = TCNT1 - start;
        OCR1A = passed < period - normal_delay ? start + uint16_t(period) : TCNT1 + normal_delay;
      } else {
        set_pin(number, true);
        OCR1A = now + ticks[number];
      }
    }

  public:
    /**
     * @brief Configures the pins and starts the timer.
     *
     * A servo doesn't get any pulses until set() is called.
     *
     * Global irqs are enabled, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
     **/
    static void init() {
      alibvr::irqs::_reserve_timer<1, alibvr::irqs::_TimerUser::Servos>();
      alibvr::internal::turn_on_power(_BV(PRTIM1));
      ((Pins::PORT = 0), ...);
      ((Pins::DDR = alibvr::ports::DataDirection::Output), ...);
      current = count;
      TCCR1B = 0;
      TCCR1A = 0;
      TCNT1 = 0;
      OCR1A = 100;
      TIFR1 = _BV(OCF1A);  // 1 clears the flag
      TIMSK1 = _BV(OCIE1A);
      TCCR1B = prescale == 1 ? _BV(CS10) : _BV(CS11);
      alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_TIMER1_COMPA>();
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        sei();
#     endif
    }

    /// @brief Stops all pulses.
    static void turn_off() {
      TIMSK1 = 0;
      TCCR1B = 0;
      ((Pins::PORT = 0), ...);
    }

    /**
     * @brief Moves a servo.
     *
     * @tparam Pin The pin of the servo.
     * @param us The length of the pulse in µs.  Usually 1000 - 2000, 1500 is the
     * center.  Many servos also accept 500 - 2400.  0 stops the pulses: the
     * servo doesn't hold its position any longer.
     **/
    template <alibvr::ports::IsPin Pin>
    static void set(uint16_t us) {
      static_assert(number<Pin>() != count, "There is no servo at this pin.");
      set(number<Pin>(), us);
    }

    /// @brief The same with the number of the servo, starting with 0.
    static void set(uint8_t number, uint16_t us) {
      if (number >= count) return;
      if (us > config.max_us) us = config.max_us;
      else if (us < config.min_us && us != 0) us = config.min_us;
      const uint16_t value = to_ticks(us);
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) ticks[number] = value;
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs =
      alibvr::irqs::Irqs().add(alibvr::irqs::Irq::IRQ_TIMER1_COMPA);

    /// @brief The irq handler, which is registered by ALIBVR_SERVOS.
    static void handle(alibvr::irqs::Irq) { next_pulse(); }
  };
}

/**
 * @brief Registers the irq handler of servo::Servos.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The Servos.  Usually the name of a `typedef`.
 **/
#define ALIBVR_SERVOS(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
