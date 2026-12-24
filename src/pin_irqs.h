#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

#include "irqs.h"
#include "ports.h"
#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Execute a function when an input changes.
 *
 * @snippet{trimleft} example_pin_irq.cpp pin_irq_ex
 *
 * There are two kinds of irqs:
 *
 * |           | External            | Change                              |
 * | --------- | ------------------- | ----------------------------------- |
 * | Pins      | PIN_INT0, PIN_INT1  | all                                 |
 * | Condition | see Edge            | every change                        |
 * | Irqs      | one for every pin   | one for every port (B, C and D)     |
 * | Wakes from power down | only Edge::Low | yes                          |
 *
 * Don't use them for buttons.  Contacts bounce, which creates many irqs.
 * buttons.h does it correctly.
 **/

/**
 * @brief Irqs caused by pins are in this namespace.
 **/
namespace alibvr::pin_irqs {

  /// @brief The condition for an External irq.  The values are written to ISCxx.
  // [pin_irq_edges]
  enum class Edge : uint8_t {
    /// @brief The irq handler is executed again and again while the pin is low.
    Low = 0,
    Both = 1,
    Falling = 2,
    Rising = 3
  };
  // [pin_irq_edges]

  typedef void (*Task)();

  /**
   * @brief The irq of PIN_INT0 or PIN_INT1.  Has only static functions.
   *
   * Must be registered with ALIBVR_PIN_IRQ.
   *
   * @tparam Pin Either PIN_INT0 or PIN_INT1.
   * @tparam edge The condition.
   * @tparam task Executed in the irq handler.
   **/
  template <alibvr::ports::IsPin Pin, Edge edge, Task task>
  class External {
    static constexpr bool is_0 = std::is_same_v<Pin, PIN_INT0>;
    static_assert(is_0 || std::is_same_v<Pin, PIN_INT1>,
                  "External irqs are only possible with PIN_INT0 and PIN_INT1.  "
                  "Use Change for other pins.");
    static_assert(internal::is_set<task>, "A pin irq needs a task.");

    static constexpr uint8_t bit = is_0 ? INT0 : INT1;
    static_assert(INTF0 == INT0 && INTF1 == INT1);

  public:
    /**
     * @brief Changes before enable() are ignored.
     *
     * Doesn't change the pin: use `Pin::setToInput(...)`.
     *
     * Global irqs are enabled, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
     **/
    static void enable() {
      constexpr uint8_t position = is_0 ? ISC00 : ISC10;
      EIMSK &= ~_BV(bit);  // Changing the condition might cause an irq.
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        EICRA = (EICRA & ~(0b11 << position)) | static_cast<uint8_t>(edge) << position;
      }
      EIFR = _BV(bit);  // 1 clears the flag
      EIMSK |= _BV(bit);
      alibvr::irqs::require_irq_task<is_0 ? alibvr::irqs::Irq::IRQ_INT0 : alibvr::irqs::Irq::IRQ_INT1>();
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        sei();
#     endif
    }

    static void disable() { EIMSK &= ~_BV(bit); }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs =
      alibvr::irqs::Irqs().add(is_0 ? alibvr::irqs::Irq::IRQ_INT0 : alibvr::irqs::Irq::IRQ_INT1);

    /// @brief The irq handler, which is registered by ALIBVR_PIN_IRQ.
    static void handle(alibvr::irqs::Irq) { task(); }
  };

  /**
   * @brief The pin change irqs of any number of pins.  Has only static functions.
   *
   * Must be registered with ALIBVR_PIN_IRQ.
   *
   * All pins on a port share one irq.  If there are two different Change
   * classes with pins on the same port, both tasks are executed if any of
   * those pins changes.  The task has to read the pins to find out what has
   * happened.  Very short pulses might already be over.
   *
   * @tparam task Executed in the irq handler.
   * @tparam Pins All pins.
   **/
  template <Task task, alibvr::ports::IsPin... Pins>
  class Change {
    static_assert(internal::is_set<task>, "A pin irq needs a task.");
    static_assert(sizeof...(Pins) > 0 && ((Pins::bit >= 0) && ...), "Add at least one pin.");

    template <alibvr::ports::Port port>
    static consteval uint8_t mask() {
      return ((Pins::port == port ? _BV(Pins::bit) : 0) | ...);
    }

    /// @brief Calls f with the bit in PCICR, the mask register, the mask and
    /// the irq of every port, which is used.
    static void for_each_port(auto f) {
      using enum alibvr::ports::Port;
      using enum alibvr::irqs::Irq;
      if constexpr (mask<B>() != 0) f.template operator()<PCIE0, mask<B>(), IRQ_PCINT0>(PCMSK0);
      if constexpr (mask<C>() != 0) f.template operator()<PCIE1, mask<C>(), IRQ_PCINT1>(PCMSK1);
      if constexpr (mask<D>() != 0) f.template operator()<PCIE2, mask<D>(), IRQ_PCINT2>(PCMSK2);
    }

  public:
    /// @brief See External::enable().
    static void enable() {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        for_each_port([]<uint8_t bit, uint8_t pins, alibvr::irqs::Irq irq>(volatile uint8_t& pcmsk) {
          // Another class might already use this port, don't clear its flag.
          if (pcmsk == 0) PCIFR = _BV(bit);
          pcmsk |= pins;
          PCICR |= _BV(bit);
          alibvr::irqs::require_irq_task<irq>();
        });
      }
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        sei();
#     endif
    }

    static void disable() {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        for_each_port([]<uint8_t bit, uint8_t pins, alibvr::irqs::Irq>(volatile uint8_t& pcmsk) {
          pcmsk &= ~pins;
        });
      }
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = [] {
      using enum alibvr::ports::Port;
      alibvr::irqs::Irqs result;
      if (mask<B>() != 0) result.add(alibvr::irqs::Irq::IRQ_PCINT0);
      if (mask<C>() != 0) result.add(alibvr::irqs::Irq::IRQ_PCINT1);
      if (mask<D>() != 0) result.add(alibvr::irqs::Irq::IRQ_PCINT2);
      return result;
    }();

    /// @brief The irq handler, which is registered by ALIBVR_PIN_IRQ.
    static void handle(alibvr::irqs::Irq) { task(); }
  };
}

/**
 * @brief Registers the irq handler of pin_irqs::External or pin_irqs::Change.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The class.  Usually the name of a `typedef`.
 **/
#define ALIBVR_PIN_IRQ(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
