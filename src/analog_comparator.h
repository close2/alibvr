#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#include "irqs.h"
#include "ports.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"
#include "internal/power_reduction.h"


/**
 * @file
 *
 * @brief Compares two voltages, without the adc.
 *
 * @snippet{trimleft} example_analog_comparator.cpp analog_comparator_ex
 *
 * The comparator is always active.  It reacts within 1 us, an adc conversion takes at
 * least 13 us.
 **/


/**
 * @brief Analog comparator related code is in this namespace.
 **/
namespace alibvr::analog_comparator {

  // [analog_comparator_enums]
  enum class Positive : uint8_t {
    /// @brief PIN_AIN0 (6, D6)
    Ain0,
    /// @brief The internal reference voltage (1.0 - 1.2 V).
    V1_1
  };

  /// @brief When the task is executed.  The values are written to ACIS1 and ACIS0.
  enum class Edge : uint8_t {
    Both = 0,
    /// @brief The positive voltage gets lower than the negative one.
    Falling = 2,
    /// @brief The positive voltage gets higher than the negative one.
    Rising = 3
  };
  // [analog_comparator_enums]

  typedef void (*Task)();

  // [analog_comparator_config]
  struct Config {
    Positive positive = Positive::Ain0;
    /// @brief PIN_AIN1() (7, D7), or PIN_ADC0() - PIN_ADC5().  The adc must be turned off
    /// for the PIN_ADC*.
    alibvr::ports::AnyPin negative = PIN_AIN1();

    Edge edge = Edge::Both;
    /// @brief Executed in the irq handler.
    Task task = nullptr;

    /// @brief The comparator replaces PIN_ICP1.  See input_capture.h
    bool trigger_input_capture = false;
  };
  // [analog_comparator_config]

  /**
   * @brief The analog comparator.  Has only static functions.
   *
   * Must be registered with ALIBVR_ANALOG_COMPARATOR if it has a task.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config = {}>
  class Comparator {
    typedef alibvr::ports::PinOf<config.negative> Negative;
    static constexpr bool has_ain0 = config.positive == Positive::Ain0;
    static constexpr bool has_ain1 = std::is_same_v<Negative, PIN_AIN1>;
    static_assert(has_ain1 || (Negative::port == alibvr::ports::Port::C && Negative::bit >= 0 &&
                               Negative::bit <= 5),
                  "The negative input must be PIN_AIN1() or PIN_ADC0() - PIN_ADC5().");

    static constexpr uint8_t acsr = (has_ain0 ? 0 : _BV(ACBG)) |
                                    (config.trigger_input_capture ? _BV(ACIC) : 0) |
                                    static_cast<uint8_t>(config.edge) << ACIS0;
    static constexpr uint8_t didr1 = (has_ain0 ? _BV(AIN0D) : 0) | (has_ain1 ? _BV(AIN1D) : 0);

    /// @brief Changing the source of the input capture may cause a wrong capture.
    static uint8_t stop_captures() {
      const uint8_t timsk1 = TIMSK1;
      if constexpr (config.trigger_input_capture) TIMSK1 = timsk1 & ~_BV(ICIE1);
      return timsk1;
    }
    static void restore_captures(uint8_t timsk1) {
      if constexpr (config.trigger_input_capture) {
        TIFR1 = _BV(ICF1);  // 1 clears the flag
        TIMSK1 = timsk1;
      } else {
        (void) timsk1;
      }
    }

  public:
    static constexpr bool has_task = internal::is_set<config.task>;

    /**
     * @brief Configures the pins and starts the comparator.
     *
     * The pins become analog inputs:  until turn_off() is called, `PIN` is always 0.
     *
     * With one of the PIN_ADC* as input the adc is turned off.
     *
     * If there is a task global irqs are enabled, unless `ALIBVR_NO_GLOBAL_IRQ` is
     * defined.
     **/
    static void init() {
      using alibvr::ports::PullUp;
      const uint8_t timsk1 = stop_captures();
      ACSR = _BV(ACD);  // Without irqs.  Changing the other bits might cause one.
      if constexpr (has_ain0) PIN_AIN0::setToInput(PullUp::Off);
      Negative::setToInput(PullUp::Off);
      DIDR1 |= didr1;
      if constexpr (has_ain1) {
        ADCSRB &= ~_BV(ACME);
      } else {
        alibvr::internal::turn_on_power(_BV(PRADC));  // The multiplexer is a part of the adc.
        ADCSRA &= ~_BV(ADEN);
        // In this order:  according to the errata of similar chips the multiplexer turns itself
        // off, if one of the internal inputs is still selected.
        ADMUX = (ADMUX & 0xF0) | Negative::bit;
        ADCSRB |= _BV(ACME);
        DIDR0 |= _BV(Negative::bit);
      }
      ACSR = acsr;
      // The reference voltage needs up to 70 us, the comparator less than 1.
      __builtin_avr_delay_cycles((has_ain0 ? 1 : 70) * (F_CPU / 1000000 + 1) + 4);
      ACSR = acsr | _BV(ACI);  // 1 clears the flag
      restore_captures(timsk1);
      if constexpr (has_task) {
        ACSR = acsr | _BV(ACIE);
        alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_ANALOG_COMP>();
#       if !defined ALIBVR_NO_GLOBAL_IRQ
          sei();
#       endif
      }
    }

    /// @brief Saves power, and the pins are normal inputs again.
    static void turn_off() {
      const uint8_t timsk1 = stop_captures();
      ACSR &= ~_BV(ACIE);
      ACSR = _BV(ACD) | _BV(ACI);
      restore_captures(timsk1);
      DIDR1 &= ~didr1;
      if constexpr (!has_ain1) {
        DIDR0 &= ~_BV(Negative::bit);
        ADCSRB &= ~_BV(ACME);
      }
    }

    /// @brief Is the positive voltage higher than the negative one?
    [[nodiscard]] static bool is_higher() { return ACSR & _BV(ACO); }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs =
      alibvr::irqs::Irqs().add(alibvr::irqs::Irq::IRQ_ANALOG_COMP);

    /// @brief The irq handler, which is registered by ALIBVR_ANALOG_COMPARATOR.
    static void handle(alibvr::irqs::Irq) {
      if constexpr (has_task) config.task();
    }
  };
}

/**
 * @brief Registers the task of a Comparator.
 *
 * Must be used outside of functions, classes and namespaces.  Only necessary if the
 * comparator has a task.
 *
 * @param ... The Comparator.  Usually the name of a `typedef`.
 **/
#define ALIBVR_ANALOG_COMPARATOR(...) \
  static_assert(__VA_ARGS__::has_task, "Only register comparators with a task."); \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
