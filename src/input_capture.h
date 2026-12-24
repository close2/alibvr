#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

#include "irqs.h"
#include "ports.h"
#include "internal/clock_select.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"
#include "internal/power_reduction.h"

#include <optional>


/**
 * @file
 *
 * @brief Measures frequencies and pulses at PIN_ICP1 (8, B0) with Timer1.
 *
 * @snippet{trimleft} example_input_capture.cpp input_capture_ex
 *
 * The hardware stores the value of the counter when the input changes.  Other irq
 * handlers therefore don't make the result less precise.
 *
 * Irqs must not be disabled for longer than 32768 units (2 ms at 16 MHz with prescale 1).
 *
 * All times are in units of `prescale / F_CPU`.  See InputCapture::to_us() and
 * InputCapture::us_to_units().
 **/


/**
 * @brief Input capture related code is in this namespace.
 **/
namespace alibvr::input_capture {

  /// @brief Export of `alibvr::internal::clock_select::ClockSelect`
  typedef alibvr::internal::clock_select::ClockSelect ClockSelect;

  // [input_capture_enums]
  enum class Measure : uint8_t {
    /// @brief The time between two equal edges.
    Period,
    /// @brief The time from Config::edge until the opposite edge.
    Pulse,
    /// @brief Both.  For instance to calculate the duty cycle of a pwm signal.
    PeriodAndPulse
  };

  enum class Edge : uint8_t {
    Falling = 0,  // Pulses are low
    Rising = 1    // Pulses are high
  };
  // [input_capture_enums]

  /// @brief An edge, for Config::task.
  // [input_capture_event]
  struct Event {
    /// @brief When it has happened, in units.  Overflows, but the difference between two
    /// times is still correct.
    uint32_t time;
    bool is_rising;
  };
  // [input_capture_event]

  // [input_capture_config]
  struct Config {
    Measure measure = Measure::Period;
    Edge edge = Edge::Rising;

    /// @brief 1, 8, 64, 256 or 1024.  1 has the best resolution.
    ClockSelect prescale = ClockSelect::Clock1;

    /// @brief If there is no edge for this time, the signal is gone.  Must be longer than
    /// the longest time you want to measure.
    uint32_t timeout_us = 1000000;

    /// @brief Ignores changes which are shorter than 4 cycles of F_CPU.
    bool noise_canceler = false;
    alibvr::ports::PullUp pull_up = alibvr::ports::PullUp::Off;

    /// @brief Executed in the irq handler for every edge which is needed for the
    /// measurement.
    void (*task)(Event) = nullptr;
  };
  // [input_capture_config]

  /// @brief The value of the CS1x bits.  0 if not possible.
  consteval uint8_t _clock_select(ClockSelect prescale) {
    switch (prescale) {
      case ClockSelect::Clock1: return 1;
      case ClockSelect::Clock8: return 2;
      case ClockSelect::Clock64: return 3;
      case ClockSelect::Clock256: return 4;
      case ClockSelect::Clock1024: return 5;
      default: return 0;
    }
  }

  /**
   * @brief Measures the signal at PIN_ICP1.  Has only static functions.
   *
   * Must be registered with ALIBVR_INPUT_CAPTURE.  Timer1 can't be used for anything
   * else.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config = {}>
  class InputCapture {
    static constexpr uint8_t clock_select = _clock_select(config.prescale);
    static_assert(clock_select != 0, "The prescale must be 1, 8, 64, 256 or 1024.");

    // units = us * F_CPU / (prescale * 1000000)
    static constexpr uint64_t divisor = uint64_t(1000000) * static_cast<uint16_t>(config.prescale);
    static constexpr uint64_t timeout = config.timeout_us * uint64_t(F_CPU) / divisor;
    static_assert(timeout > 0 && timeout < 0x80000000,
                  "timeout_us doesn't fit into 31 bits.  Use a higher prescale.");
    static constexpr uint16_t timeout_overflows = timeout >> 16;

    static constexpr bool has_period = config.measure != Measure::Pulse;
    static constexpr bool has_pulse = config.measure != Measure::Period;

    static constexpr uint8_t tccrb = (config.noise_canceler ? _BV(ICNC1) : 0) | clock_select;
    static constexpr uint8_t start_edge = config.edge == Edge::Rising ? _BV(ICES1) : 0;

    static constexpr uint32_t units_per_second = F_CPU / static_cast<uint16_t>(config.prescale);

    /// @brief The upper 16 bits of the time.
    static inline constinit uint16_t overflows = 0;
    /// @brief The time of the last start edge, if there is one.
    static inline constinit uint32_t start = 0;
    static inline constinit bool has_start = false;
    /// @brief The last measurements.  0 if there is none.
    static inline constinit uint32_t last_period = 0;
    static inline constinit uint32_t last_pulse = 0;

    static void forget() {
      has_start = false;
      last_period = 0;
      last_pulse = 0;
    }

    static void on_overflow() {
      overflows++;
      // This has to be done here:  overflows itself overflows as well.
      if (uint16_t(overflows - uint16_t(start >> 16)) > timeout_overflows + 1) forget();
    }

    /// @brief The current value of the signal.
    static bool is_high() {
      // The comparator replaces the pin.  See analog_comparator.h
      if (ACSR & _BV(ACIC)) return ACSR & _BV(ACO);
      return PIN_ICP1::PIN;
    }

    /// @brief Waits for the other edge.
    static void set_edge(uint8_t edge) {
      TCCR1B = tccrb | edge;
      TIFR1 = _BV(ICF1);  // Changing the edge might set the flag.  1 clears it.
    }

    static void on_capture() {
      const uint16_t value = ICR1;
      // The timer has overflowed, but the irq handler for it is executed later.
      if (TIFR1 & _BV(TOV1)) {
        TIFR1 = _BV(TOV1);
        on_overflow();
        // The timer has already passed this value again?  Then it was stored before the overflow.
        if (value > TCNT1) return on_edge(uint32_t(uint16_t(overflows - 1)) << 16 | value);
      }
      on_edge(uint32_t(overflows) << 16 | value);
    }

    static void on_edge(uint32_t time) {
      const uint8_t edge = has_pulse ? TCCR1B & _BV(ICES1) : start_edge;
      const bool is_start = edge == start_edge;
      if constexpr (has_pulse) set_edge(edge ^ _BV(ICES1));

      const uint32_t duration = time - start;
      if (has_start && duration > timeout) forget();
      if (is_start) {
        if (has_period && has_start) last_period = duration;
        start = time;
        has_start = true;
      } else if (has_start) {
        last_pulse = duration;
      }
      if constexpr (internal::is_set<config.task>) config.task({time, edge != 0});

      if constexpr (has_pulse) {
        // If the next edge happened before set_edge(), we would wait for the wrong one.
        if (is_high() != (edge != 0)) {
          __builtin_avr_delay_cycles(8);  // The hardware needs a few cycles to set the flag.
          if (!(TIFR1 & _BV(ICF1))) {
            set_edge(edge);
            // We don't know when the pulse has started, which ends with the next edge.
            if (!is_start) has_start = false;
          }
        }
      }
    }

    /// @brief Returns a measurement, unless the signal is gone.
    static std::optional<uint32_t> get(const uint32_t& measurement) {
      uint32_t result;
      bool is_gone;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        result = measurement;
        is_gone = current() - start > timeout;
      }
      if (result == 0 || is_gone) return {};
      return result;
    }

    /// @brief The current time.  Irqs must be disabled.
    static uint32_t current() {
      uint16_t counter = TCNT1;
      uint16_t high = overflows;
      if (TIFR1 & _BV(TOV1)) {
        counter = TCNT1;  // The first value might be from before the overflow.
        high++;
      }
      return uint32_t(high) << 16 | counter;
    }

  public:
    /**
     * @brief Configures the pin and starts the timer.
     *
     * Global irqs are enabled, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
     **/
    static void init() {
      alibvr::irqs::_reserve_timer<1, alibvr::irqs::_TimerUser::InputCapture>();
      alibvr::internal::turn_on_power(_BV(PRTIM1));
      PIN_ICP1::setToInput(config.pull_up);
      TIMSK1 = 0;
      TCCR1A = 0;
      TCCR1B = 0;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        forget();
        overflows = 0;
        TCNT1 = 0;
        TCCR1B = tccrb | start_edge;
        TIFR1 = _BV(ICF1) | _BV(TOV1);  // 1 clears old irqs
        TIMSK1 = _BV(ICIE1) | _BV(TOIE1);
      }
      alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_TIMER1_CAPT>();
      alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_TIMER1_OVF>();
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        sei();
#     endif
    }

    /// @brief Stops the timer.
    static void turn_off() {
      TIMSK1 = 0;
      TCCR1B = 0;
      forget();
    }

    /// @brief The last period in units.  Nothing if there is no signal.
    [[nodiscard]] static std::optional<uint32_t> period() requires has_period { return get(last_period); }

    /// @brief The length of the last pulse in units.  Nothing if there was no pulse.
    [[nodiscard]] static std::optional<uint32_t> pulse() requires has_pulse { return get(last_pulse); }

    /// @brief The frequency in Hz.  Nothing if there is no signal.
    ///
    /// Slow signals are more precise, if you calculate with period().
    [[nodiscard]] static std::optional<uint32_t> frequency() requires has_period {
      const std::optional<uint32_t> units = period();
      if (!units) return {};
      return (units_per_second + *units / 2) / *units;
    }

    /// @brief Forgets the last measurements.  The next one is a new one.
    static void clear() { ATOMIC_BLOCK(ATOMIC_RESTORESTATE) forget(); }

    /// @brief The current time in units.  For comparisons with Event::time.
    [[nodiscard]] static uint32_t now() {
      uint32_t result;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) result = current();
      return result;
    }

    /// @brief Calculated at compile time.
    template <uint32_t us>
    static consteval uint32_t us_to_units() {
      constexpr uint64_t units = (us * uint64_t(F_CPU) + divisor / 2) / divisor;
      static_assert(units <= 0xFFFFFFFF, "This is too long.  Use a higher prescale.");
      return units;
    }

    /// @brief Converts a measurement to us.  Fast if F_CPU is 1, 2, 4, 8 or 16 MHz.
    static constexpr uint32_t to_us(uint32_t units) {
      constexpr uint64_t common = std::gcd(divisor, uint64_t(F_CPU));
      constexpr uint32_t numerator = divisor / common;
      constexpr uint32_t denominator = F_CPU / common;
      if constexpr (numerator == 1) return units / denominator;
      else if constexpr (denominator == 1) return units * numerator;
      else return units * uint64_t(numerator) / denominator;
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = alibvr::irqs::Irqs()
      .add(alibvr::irqs::Irq::IRQ_TIMER1_CAPT).add(alibvr::irqs::Irq::IRQ_TIMER1_OVF);

    /// @brief The irq handler, which is registered by ALIBVR_INPUT_CAPTURE.
    static void handle(alibvr::irqs::Irq irq) {
      if (irq == alibvr::irqs::Irq::IRQ_TIMER1_CAPT) on_capture();
      else on_overflow();
    }
  };
}

/**
 * @brief Registers the irq handler of input_capture::InputCapture.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The InputCapture.  Usually the name of a `typedef`.
 **/
#define ALIBVR_INPUT_CAPTURE(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
