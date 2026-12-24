#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <util/atomic.h>

#include "irqs.h"
#include "pin_irqs.h"
#include "ports.h"
#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Rotary encoders:  knobs which can be turned in both directions without end.
 *
 * @snippet{trimleft} example_encoder.cpp encoder_ex
 *
 * An encoder has two contacts, A and B, which connect the pins with GND:
 *
 * ```
 * A  ▔▔▔▁▁▁▁▁▁▔▔▔▔▔▔▁▁▁▁▁▁▔▔▔
 * B  ▔▔▔▔▔▔▁▁▁▁▁▁▔▔▔▔▔▔▁▁▁▁▁▁
 *     |←  1 click →|
 * ```
 *
 * If A changes first the position is incremented, otherwise decremented.
 *
 * Bouncing contacts are not a problem: while one contact bounces the other one
 * doesn't change, so that every step is immediately followed by a step back.
 *
 * Many encoders also contain a push button.  Use buttons.h for it.
 **/

/**
 * @brief Rotary encoder related code is in this namespace.
 **/
namespace alibvr::encoder {

  using alibvr::ports::AnyPin;

  /// @brief The settings of an encoder.
  // [encoder_config]
  struct Config {
    AnyPin a;
    AnyPin b;

    /// @brief How often the contacts change between two positions, in which the
    /// knob rests: 4, 2 or 1.  4 is the most common value.
    uint8_t steps_per_click = 4;
    /// @brief Change the direction.  The same as exchanging a and b.
    bool reverse = false;
    /// @brief Disable them if there are external ones.
    bool internal_pull_up = true;

    /// @brief The position never leaves this range.
    int16_t min = std::numeric_limits<int16_t>::min();
    int16_t max = std::numeric_limits<int16_t>::max();
    /// @brief Continue with min after max, instead of stopping there.
    bool wrap = false;

    /// @brief Executed in the irq handler for every click, even if the position has
    /// already reached min or max.  The argument is 1 or -1.
    void (*on_click)(int8_t direction) = nullptr;
  };
  // [encoder_config]

  /**
   * @brief A rotary encoder.  Has only static functions.
   *
   * Must be registered with ALIBVR_ENCODER.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config>
  class Encoder {
    static_assert(config.a.bit >= 0 && config.b.bit >= 0, "Set both pins of the encoder: .a and .b");
    static_assert(config.steps_per_click == 1 || config.steps_per_click == 2 || config.steps_per_click == 4,
                  "steps_per_click must be 1, 2 or 4.");
    static_assert(config.min < config.max, "min must be smaller than max.");

    typedef alibvr::ports::PinOf<config.reverse ? config.b : config.a> A;
    typedef alibvr::ports::PinOf<config.reverse ? config.a : config.b> B;

    /// @brief In the order of the rotation: 0 - 3.  Both contacts are open in state 2.
    static inline constinit uint8_t state = 0;
    /// @brief Since the last click.
    static inline constinit int8_t steps = 0;
    static inline constinit volatile int16_t current = config.min > 0 ? config.min : config.max < 0 ? config.max : 0;
    static inline constinit volatile int8_t new_clicks = 0;

    static uint8_t read_state() {
      const uint8_t pins = alibvr::ports::get_pins<alibvr::ports::IOReg::PINx, B, A>();
      // The contacts change in the order 3, 2, 0, 1 (gray code).  This converts it to
      // 2, 3, 0, 1.
      return pins ^ pins >> 1;
    }

    /// @brief Positions, in which the knob rests.
    static bool is_rest(uint8_t s) {
      if constexpr (config.steps_per_click == 4) return s == 2;
      else if constexpr (config.steps_per_click == 2) return !(s & 1);
      else return true;
    }

    static void click(int8_t direction) {
      const int8_t clicks = new_clicks;
      if (clicks != (direction > 0 ? 127 : -127)) new_clicks = clicks + direction;

      const int16_t position = current;
      if (position == (direction > 0 ? config.max : config.min)) {
        if constexpr (config.wrap) current = direction > 0 ? config.min : config.max;
      } else {
        current = position + direction;
      }
      if constexpr (internal::is_set<config.on_click>) config.on_click(direction);
    }

    static void on_change() {
      const uint8_t now = read_state();
      const uint8_t difference = (now - state) & 0b11;
      if (difference == 0) return;  // Another pin of the same port has changed.
      state = now;
      // 2: Both contacts have changed, at least one step was missed.  The direction is
      // not known, but the other steps of the same click are enough.
      if (difference == 1) steps++;
      else if (difference == 3) steps--;

      if (!is_rest(now)) return;
      constexpr int8_t necessary = config.steps_per_click == 1 ? 1 : 2;
      const int8_t s = steps;
      // Always starting with 0 makes sure that the position of the clicks never moves.
      steps = 0;
      if (s >= necessary) click(1);
      else if (s <= -necessary) click(-1);
    }

    typedef alibvr::pin_irqs::Change<on_change, A, B> Irq;

  public:
    /// @brief Configures the pins, and enables global irqs unless
    /// `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      using alibvr::ports::PullUp;
      constexpr PullUp pull_up = config.internal_pull_up ? PullUp::On : PullUp::Off;
      A::setToInput(pull_up);
      B::setToInput(pull_up);
      __builtin_avr_delay_cycles(100);  // Pull ups are slow.
      state = read_state();
      steps = 0;
      Irq::enable();
    }

    static void turn_off() { Irq::disable(); }

    /// @brief The number of clicks since the start.  Starts with 0 (or the closest
    /// value between min and max).
    [[nodiscard]] static int16_t position() {
      int16_t result;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) result = current;
      return result;
    }

    /// @brief Values outside of min and max are corrected.
    static void set_position(int16_t position) {
      if (position > config.max) position = config.max;
      if (position < config.min) position = config.min;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) current = position;
    }

    /// @brief Returns the clicks since the last call (-127 - 127).  Independent of
    /// position(), min and max.
    [[nodiscard]] static int8_t clicks() {
      int8_t result;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        result = new_clicks;
        new_clicks = 0;
      }
      return result;
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = Irq::irqs;

    /// @brief The irq handler, which is registered by ALIBVR_ENCODER.
    static void handle(alibvr::irqs::Irq) { on_change(); }
  };
}

/**
 * @brief Registers the irq handler of an encoder::Encoder.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The Encoder.  Usually the name of a `typedef`.
 **/
#define ALIBVR_ENCODER(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
