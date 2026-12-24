#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <util/atomic.h>

#include "ports.h"
#include "text.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Text displays with an HD44780 (or a compatible) controller.
 *
 * @snippet{trimleft} example_lcd.cpp lcd_ex
 *
 * Only the upper 4 data pins of the display are used.  R/W of the display must
 * be connected with GND: instead of asking the display if it is ready, the
 * functions wait long enough.
 **/


/**
 * @brief LCD related code is in this namespace.
 **/
namespace alibvr::lcd {

  using alibvr::ports::AnyPin;

  /// @brief The size of the display, and the pins which are connected to it.
  // [lcd_config]
  struct Config {
    uint8_t columns = 16;
    uint8_t rows = 2;

    AnyPin d7;
    AnyPin d6;
    AnyPin d5;
    AnyPin d4;
    AnyPin enable;           // E
    AnyPin register_select;  // RS
  };
  // [lcd_config]

  /**
   * @brief A text display.  Has only static functions.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config>
  class Lcd {
    typedef alibvr::ports::PinOf<config.enable> Enable;
    typedef alibvr::ports::PinOf<config.register_select> RegisterSelect;

    static_assert(config.d7.bit >= 0 && config.d6.bit >= 0 && config.d5.bit >= 0 && config.d4.bit >= 0 &&
                  config.enable.bit >= 0 && config.register_select.bit >= 0,
                  "Set all pins of the display: .d7, .d6, .d5, .d4, .enable and .register_select.");
    static_assert(config.rows >= 1 && config.rows <= 4 && config.columns >= 1 && config.columns <= 40 &&
                  config.rows * config.columns <= 80,
                  "The controller supports up to 80 characters in up to 4 rows.");

    template <uint32_t us>
    static void wait() { __builtin_avr_delay_cycles((us * uint64_t(F_CPU) + 999999) / 1000000); }

    template <alibvr::ports::IOReg io>
    static void set_data_pins(uint8_t value) {
      using alibvr::ports::PinOf;
      // An irq handler might change other pins of the same port.
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        alibvr::ports::set_pins<io, PinOf<config.d7>, PinOf<config.d6>,
                                    PinOf<config.d5>, PinOf<config.d4>>(value);
      }
    }

    static void send_nibble(uint8_t nibble) {
      set_data_pins<alibvr::ports::IOReg::PORTx>(nibble);
      Enable::PORT = 1;
      wait<1>();
      Enable::PORT = 0;
      wait<1>();
    }

    static void send(uint8_t c) {
      send_nibble(c >> 4);
      send_nibble(c & 0xF);
      wait<60>();  // Typically 37 us, but the slowest displays need 53 us.
    }

    static void put(char c) { write(static_cast<uint8_t>(c)); }

  public:
    /// @brief Configures the pins, and clears the display.  Takes 60ms.
    static void init() {
      using namespace alibvr::ports;
      Enable::PORT = 0;
      RegisterSelect::PORT = 0;
      Enable::DDR = DataDirection::Output;
      RegisterSelect::DDR = DataDirection::Output;
      set_data_pins<IOReg::DDRx>(0xF);

      // The display might currently wait for 8 bits, for the first or for the
      // second half of a byte.  After sending "8 bits" 3 times this is known.
      wait<50000>();
      send_nibble(0b0011);
      wait<5000>();
      send_nibble(0b0011);
      wait<150>();
      send_nibble(0b0011);
      wait<150>();
      send_nibble(0b0010);  // 4 bits
      wait<60>();

      command(config.rows == 1 ? 0b00100000 : 0b00101000);
      command(0b00000110);  // Move the cursor to the right after every character.
      clear();
      turn_on();
    }

    /// @brief Sends a command.  See the datasheet of the display.
    static void command(uint8_t c) {
      RegisterSelect::PORT = 0;
      send(c);
    }

    /// @brief Removes everything, and moves the cursor to the start.
    static void clear() {
      command(0b00000001);
      wait<2500>();
    }

    /// @brief The display is on after init().
    static void turn_on(bool show_cursor = false, bool blink = false) {
      command(0b00001100 | show_cursor << 1 | blink);
    }

    /// @brief The content is not lost.
    static void turn_off() { command(0b00001000); }

    /// @brief Continue at this position.  The first one is 0, 0.
    static void move_to(uint8_t column, uint8_t row) {
      // In a display with 4 rows, row 2 is the continuation of row 0.
      uint8_t address = column;
      if (row & 1) address += 0x40;
      if (row & 2) address += config.columns;
      command(0b10000000 | address);
    }

    /// @brief Shows a single character.
    static void write(uint8_t c) {
      RegisterSelect::PORT = 1;
      send(c);
    }

    /**
     * @brief Shows text and numbers.  See uart::Uart::print() for the possible
     * arguments.
     *
     * There are no line breaks.  Use move_to().
     **/
    static void print(auto... values) {
      (alibvr::text::print<put>(values), ...);
    }

    /**
     * @brief Creates your own character.  Use `char(code)` to print it.
     *
     * Call move_to() before you continue to print.
     *
     * @param code 0 - 7
     * @param rows Every byte is one row with 5 pixels.  Bit 4 is on the left
     * side.
     **/
    static void define_character(uint8_t code, const uint8_t (&rows)[8]) {
      command(0b01000000 | (code & 7) << 3);
      for (const uint8_t row : rows) write(row);
    }
  };
}
