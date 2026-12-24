#pragma once

#include <stdint.h>

#include "clock.h"
#include "ports.h"
#include "tasks.h"
#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Buttons and keypads.
 *
 * ```
+++BUTTON_EX[^, * ]+++
 * ```
 *
 * All pins are read every 5ms by a task.  No irqs are used, because the
 * contacts of a button bounce: a single press creates many short pulses.
 *
 * Buttons must be registered with ALIBVR_BUTTONS, otherwise linking fails with
 * `undefined reference to ALIBVR_BUTTONS_is_missing_for_port_..._bit_...`
 * (port 0 is B, 1 is C and 2 is D).
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief Button related code is in this namespace.
 **/
namespace alibvr::buttons {

  /// @brief The time between two samples.
  inline constexpr uint8_t sample_ms = 5;

  typedef void (*Task)();

  /// @brief How the button is connected.
  // «BUTTON_CONFIG[^  ,]»
  enum class Connection : uint8_t {
    /// @brief Between pin and GND.  The internal pull up is used.
    ToGround,
    /// @brief Between pin and GND, with an external pull up resistor.
    ToGroundWithResistor,
    /// @brief Between pin and VCC.  Needs an external pull down resistor.
    ToVcc
  };

  /// @brief All settings of a button.
  struct Config {
    Connection connection = Connection::ToGround;

    /// @brief All tasks are executed by ALIBVR_EXEC_TASKS, not in an irq handler.
    Task on_press = nullptr;
    Task on_release = nullptr;
    /// @brief The button has been released before long_press_ms.
    Task on_click = nullptr;
    /// @brief The button has been pressed for long_press_ms.
    Task on_long_press = nullptr;

    /// @brief The input must be stable for this time.
    uint16_t debounce_ms = 20;
    uint16_t long_press_ms = 500;
    /// @brief If not 0, on_long_press is executed again and again.
    uint16_t repeat_ms = 0;
  };
  /*¤*/

  consteval uint16_t _samples(uint16_t ms) {
    return ms <= sample_ms ? 1 : (ms + sample_ms - 1) / sample_ms;
  }

  /// @brief The reference is resolved by _mark_as_registered().
  template <typename Pin>
  [[gnu::always_inline]] inline void _require_registration() {
    asm volatile(
      ".pushsection .alibvr.checks,\"R\",@progbits\n\t"
      ".word ALIBVR_BUTTONS_is_missing_for_port_%c0_bit_%c1\n\t"
      ".popsection"
      :: "n" (static_cast<uint8_t>(Pin::port)), "n" (Pin::bit));
  }

  template <typename Pin>
  [[gnu::always_inline]] inline void _mark_as_registered() {
    asm volatile(
      ".ifndef ALIBVR_BUTTONS_is_missing_for_port_%c0_bit_%c1\n\t"
      ".global ALIBVR_BUTTONS_is_missing_for_port_%c0_bit_%c1\n\t"
      ".set ALIBVR_BUTTONS_is_missing_for_port_%c0_bit_%c1, 0\n\t"
      ".endif"
      :: "n" (static_cast<uint8_t>(Pin::port)), "n" (Pin::bit));
  }

  /**
   * @brief A single button.  Has only static functions.
   *
   * @tparam Pin The pin.
   * @tparam config The settings.  See Config.
   **/
  template <alibvr::ports::IsPin Pin, Config config = {}>
  class Button {
    static constexpr uint16_t debounce = _samples(config.debounce_ms);
    static constexpr uint16_t long_press = _samples(config.long_press_ms);
    static constexpr uint16_t repeat = config.repeat_ms == 0 ? 0 : _samples(config.repeat_ms);
    static_assert(debounce <= 255, "debounce_ms is too long.");
    static_assert(repeat <= long_press, "repeat_ms must not be longer than long_press_ms.");

    /// @brief Without on_click and on_long_press the duration isn't needed.
    static constexpr bool measures_duration = internal::is_set<config.on_click> || internal::is_set<config.on_long_press>;
    typedef std::conditional_t<long_press < 255, uint8_t, uint16_t> duration_t;

    static inline constinit bool pressed = false;
    static inline constinit uint8_t changed_for = 0;
    static inline constinit duration_t pressed_for = 0;

  public:
    /// @brief Configures the pin as input.
    static void init() {
      using alibvr::ports::PullUp;
      Pin::setToInput(config.connection == Connection::ToGround ? PullUp::On : PullUp::Off);
      _require_registration<Pin>();
    }

    /// @brief Is the button pressed?  This is the debounced value.
    [[nodiscard]] static bool is_pressed() { return pressed; }

    /// @brief Reads the pin.  Must be called every 5ms, which is done by
    /// ALIBVR_BUTTONS.
    static void sample() {
      _mark_as_registered<Pin>();
      const bool now = bool(Pin::PIN) == (config.connection == Connection::ToVcc);

      if (now == pressed) {
        changed_for = 0;
      } else if (++changed_for >= debounce) {
        changed_for = 0;
        pressed = now;
        if (now) {
          if constexpr (internal::is_set<config.on_press>) config.on_press();
          if constexpr (measures_duration) pressed_for = 0;
        } else {
          if constexpr (internal::is_set<config.on_click>) if (pressed_for < long_press) config.on_click();
          if constexpr (internal::is_set<config.on_release>) config.on_release();
        }
        return;
      }

      if constexpr (measures_duration) {
        if (pressed && pressed_for < long_press) {
          if (++pressed_for == long_press) {
            if constexpr (internal::is_set<config.on_long_press>) config.on_long_press();
          }
        } else if constexpr (repeat != 0 && internal::is_set<config.on_long_press>) {
          // Continues to count above long_press.  This way on_click isn't executed.
          if (pressed && ++pressed_for == long_press + repeat) {
            pressed_for = long_press;
            config.on_long_press();
          }
        }
      }
    }
  };

  /// @brief The pins which are connected to the rows of a Matrix.
  template <alibvr::ports::IsPin... Pins>
  struct Rows {};
  /// @brief The pins which are connected to the columns of a Matrix.
  template <alibvr::ports::IsPin... Pins>
  struct Columns {};

  /// @brief All settings of a Matrix.
  // «MATRIX_CONFIG[^  ,]»
  struct MatrixConfig {
    /// @brief Executed if a button is pressed or released.
    void (*on_change)(uint8_t row, uint8_t column, bool is_pressed) = nullptr;
    /// @brief How long it takes, until the inputs are stable after another row
    /// has been selected.  Increase it if the cables are long.
    uint8_t settle_us = 5;
  };
  /*¤*/

  template <MatrixConfig config, typename Rows, typename Columns>
  class Matrix;

  /**
   * @brief Many buttons, which are connected as a matrix (keypad).  Has only
   * static functions.
   *
   * Every button connects one row with one column.  The rows are switched to
   * GND one after the other.  The columns are inputs with pull ups.
   * No resistors are necessary.
   *
   * A button must have the same state in 4 samples (20ms).
   *
   * Without diodes in the matrix, pressing 3 buttons at the same time might
   * look like 4.
   **/
  template <MatrixConfig config, typename... Row, typename... Column>
    requires (sizeof...(Row) > 0 && sizeof...(Column) > 0 && sizeof...(Column) <= 8)
  class Matrix<config, Rows<Row...>, Columns<Column...>> {
    static constexpr uint8_t row_count = sizeof...(Row);
    static constexpr uint8_t column_count = sizeof...(Column);
    static constexpr uint8_t all_columns = (1 << column_count) - 1;

    /// @brief One bit for every column.
    struct State {
      uint8_t pressed;
      // A 2 bit counter for every column:  counter0 are the lower bits.
      uint8_t counter0, counter1;
    };
    static inline constinit State states[row_count] = {};

    /// @brief The first column is bit 0.
    template <unsigned... I>
    static uint8_t read_columns(std::index_sequence<I...>) {
      using namespace alibvr::ports;
      return ~get_bits<IOReg::PINx, Bit<Column, I>...>() & all_columns;
    }

    template <typename Pin>
    static void sample_row(uint8_t row) {
      using alibvr::ports::DataDirection;
      Pin::DDR = DataDirection::Output;
      __builtin_avr_delay_cycles(config.settle_us * (F_CPU / 100000) / 10 + 2);
      const uint8_t now = read_columns(std::make_index_sequence<column_count>());
      Pin::DDR = DataDirection::Input;

      // Counts all columns at the same time.  The counters of all columns
      // which haven't changed are set to 0.
      // «VERTICAL_COUNTER[^      ,]»
      State& s = states[row];
      const uint8_t different = now ^ s.pressed;
      s.counter1 = (s.counter1 ^ s.counter0) & different;
      s.counter0 = ~s.counter0 & different;
      // Those have counted from 3 to 0
      const uint8_t changed = different & ~(s.counter0 | s.counter1);
      s.pressed ^= changed;
      /*¤*/

      if constexpr (internal::is_set<config.on_change>) {
        for (uint8_t column = 0, bit = 1; column < column_count; column++, bit <<= 1) {
          if (changed & bit) config.on_change(row, column, now & bit);
        }
      }
    }

    template <typename First, typename...>
    struct FirstOf { typedef First type; };
    typedef typename FirstOf<Row...>::type FirstRow;

  public:
    /// @brief Configures all pins as input.
    static void init() {
      using alibvr::ports::PullUp;
      (Row::setToInput(PullUp::Off), ...);
      (Column::setToInput(PullUp::On), ...);
      _require_registration<FirstRow>();
    }

    [[nodiscard]] static bool is_pressed(uint8_t row, uint8_t column) {
      return states[row].pressed & (1 << column);
    }

    /// @brief Must be called every 5ms, which is done by ALIBVR_BUTTONS.
    static void sample() {
      _mark_as_registered<FirstRow>();
      uint8_t row = 0;
      (sample_row<Row>(row++), ...);
    }
  };

  /// @brief The task, which is registered by ALIBVR_BUTTONS.
  template <typename... Buttons>
  uint16_t _sample_all(uint16_t) {
    (Buttons::sample(), ...);
    return alibvr::clock::ms_to_units<sample_ms>();
  }
}

/**
 * @brief Registers a task, which reads all buttons.
 *
 * Must be used outside of functions, classes and namespaces, above
 * `ALIBVR_EXEC_TASKS()`.
 *
 * @param ... A list of buttons::Button and buttons::Matrix.  Usually the names
 * of `typedef`s.
 **/
#define ALIBVR_BUTTONS(...) ALIBVR_TASK(alibvr::buttons::_sample_all<__VA_ARGS__>)

#pragma pop_macro("F_CPU")
