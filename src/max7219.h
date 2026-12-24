#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/pgmspace.h>

#include "ports.h"
#include "spi.h"
#include "text.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <array>


/**
 * @file
 *
 * @brief Displays with a MAX7219 or MAX7221:  7-segment digits (Digits) and 8x8 led
 * matrices (Matrix).
 *
 * @snippet{trimleft} example_max7219.cpp max7219_ex
 *
 * Any number of modules can be connected in a row.
 **/

/**
 * @brief MAX7219 related code is in this namespace.
 **/
namespace alibvr::max7219 {

  using alibvr::ports::AnyPin;

  enum class _Register : uint8_t {
    NoOperation = 0,
    Digit0 = 1,  // to 8
    DecodeMode = 9,
    Intensity = 10,
    ScanLimit = 11,
    Shutdown = 12,  // 0: off, 1: on
    DisplayTest = 15
  };

  /// @brief All connected chips.  Every one receives 16 bits: register and value.
  template <AnyPin select_pin, uint8_t chips, uint32_t max_frequency>
  struct _Chain {
    static_assert(select_pin.bit >= 0, "Set the pin which is connected to CS (LOAD): .select");
    static_assert(chips >= 1 && chips <= 31, "count must be 1 - 31.");
    static_assert(max_frequency <= 10000000, "The highest possible frequency is 10 MHz.");

    typedef alibvr::spi::Device<alibvr::ports::PinOf<select_pin>, {.max_frequency = max_frequency}> Spi;

    /// @brief Writes a register of every chip.  f returns the value for a chip.
    static void write_all(_Register number, auto f) {
      const auto device = Spi::select();
      // The first bytes move through all chips to the last one.
      for (uint8_t chip = chips; chip-- > 0;) {
        device.transfer(static_cast<uint8_t>(number));
        device.transfer(f(chip));
      }
    }

    /// @brief Writes a register of one chip.
    static void write(uint8_t chip, _Register number, uint8_t value) {
      const auto device = Spi::select();
      for (uint8_t i = chips; i-- > 0;) {
        device.transfer(static_cast<uint8_t>(i == chip ? number : _Register::NoOperation));
        device.transfer(value);
      }
    }

    static void set_brightness(uint8_t brightness) {
      write_all(_Register::Intensity, [=](uint8_t) { return brightness > 15 ? 15 : brightness; });
    }

    static void turn_on(bool is_on) {
      write_all(_Register::Shutdown, [=](uint8_t) { return is_on; });
    }

    /// @brief Resets everything.  The registers might contain anything:  noise on the
    /// wires is enough to change them.
    static void init(uint8_t digits, uint8_t brightness) {
      Spi::init();
      turn_on(false);
      write_all(_Register::DisplayTest, [](uint8_t) { return 0; });
      write_all(_Register::DecodeMode, [](uint8_t) { return 0; });
      write_all(_Register::ScanLimit, [=](uint8_t) { return digits - 1; });
      set_brightness(brightness);
      for (uint8_t i = 0; i < 8; i++) {
        write_all(digit(i), [](uint8_t) { return 0; });
      }
      turn_on(true);
    }

    static constexpr _Register digit(uint8_t number) {
      return static_cast<_Register>(static_cast<uint8_t>(_Register::Digit0) + number);
    }
  };


  /**
   * @brief The segments of the characters from ' ' to '_'.
   *
   * ```
   *  ▁A▁       bit 7: the point
   * F   B      bit 6: A
   *  ▔G▔       ...
   * E   C      bit 0: G
   *  ▔D▔ .
   * ```
   **/
  consteval std::array<uint8_t, 64> _font() {
    std::array<uint8_t, 64> font{};
    const auto set = [&](char c, const char* segments) {
      uint8_t& bits = font[c - ' '];
      for (; *segments != 0; segments++) bits |= 0x40 >> (*segments - 'A');
    };
    set('0', "ABCDEF"); set('1', "BC");     set('2', "ABDEG"); set('3', "ABCDG");
    set('4', "BCFG");   set('5', "ACDFG");  set('6', "ACDEFG"); set('7', "ABC");
    set('8', "ABCDEFG"); set('9', "ABCDFG");
    set('A', "ABCEFG"); set('B', "CDEFG");  set('C', "ADEF");  set('D', "BCDEG");
    set('E', "ADEFG");  set('F', "AEFG");   set('G', "ACDEF"); set('H', "BCEFG");
    set('I', "EF");     set('J', "BCDE");   set('K', "ACEFG"); set('L', "DEF");
    set('M', "ACE");    set('N', "CEG");    set('O', "CDEG");  set('P', "ABEFG");
    set('Q', "ABCFG");  set('R', "EG");     set('S', "ACDFG"); set('T', "DEFG");
    set('U', "BCDEF");  set('V', "CDE");    set('W', "BDF");   set('X', "BCEFG");
    set('Y', "BCDFG");  set('Z', "ABDEG");
    set('-', "G");      set('_', "D");      set('=', "DG");    set('\'', "F");
    set('"', "BF");     set('?', "ABEG");   set('/', "BEG");   set('\\', "CFG");
    set('[', "ADEF");   set(']', "ABCD");   set('(', "ADEF");  set(')', "ABCD");
    set('*', "ABFG");   // looks like a degree sign
    return font;
  }
  inline constexpr std::array<uint8_t, 64> _font_in_flash PROGMEM = _font();

  /// @brief The segments of a character.  Small letters look like capital ones.  Unknown
  /// characters are empty.
  inline uint8_t _segments(char c) {
    uint8_t index = static_cast<uint8_t>(c) - ' ';
    if (index >= 'a' - ' ' && index <= 'z' - ' ') index -= 'a' - 'A';
    return index < 64 ? pgm_read_byte(&_font_in_flash[index]) : 0;
  }

  // [max7219_digits_config]
  struct DigitsConfig {
    AnyPin select;  // CS, LOAD
    /// @brief The number of modules.
    uint8_t count = 1;
    /// @brief The number of digits of every module.  DIG0 is the right one.
    uint8_t digits = 8;
    /// @brief Is the first module (the one which is connected to the avr) on the right
    /// side?
    bool first_is_right = false;
    /// @brief 0 - 15
    uint8_t brightness = 7;
    uint32_t max_frequency = 10000000;
  };
  // [max7219_digits_config]

  /// @brief Where and how a number is shown.  See Digits::print_number().
  // [max7219_field]
  struct Field {
    /// @brief The position of the left digit.
    uint8_t first = 0;
    /// @brief The number of digits.  A minus sign also needs one.
    uint8_t width = 8;
    /// @brief The number of digits behind the point:  with 2 the number 314 is
    /// shown as 3.14.
    uint8_t decimals = 0;
    bool leading_zeros = false;
  };
  // [max7219_field]

  /**
   * @brief 7-segment digits.  Has only static functions.
   *
   * Position 0 is the left digit.
   *
   * @tparam config The settings.  See DigitsConfig.
   **/
  template <DigitsConfig config>
  class Digits {
    typedef _Chain<config.select, config.count, config.max_frequency> Chain;
    static_assert(config.digits >= 1 && config.digits <= 8, "A module has 1 - 8 digits.");

    static inline constinit uint8_t position = 0;
    /// @brief The segments of the previous digit, if a point can be added.
    static inline constinit uint8_t previous = 0;

    static void write_digit(uint8_t number, uint8_t segments) {
      if (number >= count) return;
      const uint8_t module = number / config.digits;
      Chain::write(config.first_is_right ? config.count - 1 - module : module,
                   Chain::digit(config.digits - 1 - number % config.digits), segments);
    }

    static void put(char c) {
      const bool is_point = c == '.' || c == ',';
      if (is_point && !(previous & 0x80)) {
        write_digit(position - 1, previous | 0x80);
        previous = 0x80;
        return;
      }
      if (position >= count) {
        previous = 0x80;  // A point belongs to this character, and is ignored as well.
        return;
      }
      previous = is_point ? 0x80 : _segments(c);
      write_digit(position++, previous);
    }

  public:
    /// @brief The number of all digits.
    static constexpr uint8_t count = config.count * config.digits;

    /// @brief Removes everything and turns the display on.  Already sends data: initialize
    /// other spi devices before.
    static void init() {
      Chain::init(config.digits, config.brightness);
      move_to(0);
    }

    /// @brief 0 - 15
    static void set_brightness(uint8_t brightness) { Chain::set_brightness(brightness); }

    static void turn_on() { Chain::turn_on(true); }

    /// @brief The content is not lost, and can be changed.
    static void turn_off() { Chain::turn_on(false); }

    /// @brief Removes everything, and continues at position 0.
    static void clear() {
      for (uint8_t i = 0; i < count; i++) write_segments(i, 0);
      move_to(0);
    }

    /// @brief Turns the segments of one digit on or off.  Bit 7 is the point, 6 - 0 the
    /// segments A - G.
    static void write_segments(uint8_t position, uint8_t segments) {
      previous = 0x80;  // The next point doesn't belong to an older digit.
      write_digit(position, segments);
    }

    /// @brief print() continues at this position.
    static void move_to(uint8_t new_position) {
      position = new_position;
      previous = 0x80;
    }

    /**
     * @brief Shows text and numbers.  See uart::Uart::print() for the possible arguments.
     *
     * A point doesn't need its own digit.  Many letters look strange: try it.  Everything
     * which doesn't fit is ignored.
     **/
    static void print(auto... values) { (alibvr::text::print<put>(values), ...); }

    /**
     * @brief Shows a number at the right side of a field, and removes everything else in the
     * field.
     *
     * If it doesn't fit, all digits show a `-`.
     *
     * @tparam field See Field.
     **/
    template <Field field = {.width = count}, alibvr::text::Number T>
    static void print_number(T number) {
      static_assert(field.width > 0 && field.first + field.width <= count,
                    "The display doesn't have that many digits.");
      static_assert(field.decimals < field.width, "There is no digit left in front of the point.");
      typedef std::conditional_t<sizeof(T) <= 2, uint16_t, uint32_t> unsigned_t;
      static_assert(sizeof(T) <= 4, "Only numbers with up to 32 bits are possible.");
      unsigned_t rest = number;
      bool is_negative = false;
      if constexpr (std::is_signed_v<T>) {
        if (number < 0) {
          is_negative = true;
          rest = -rest;
        }
      }
      uint8_t digits[field.width];
      for (uint8_t i = 0; i < field.width; i++) {  // The last digit is calculated first.
        uint8_t& segments = digits[field.width - 1 - i];
        if (rest != 0 || i <= field.decimals ||
            (field.leading_zeros && !(is_negative && i == field.width - 1))) {
          segments = _segments('0' + rest % 10);
          rest /= 10;
          if (i == field.decimals && i != 0) segments |= 0x80;
        } else if (is_negative) {
          segments = _segments('-');
          is_negative = false;
        } else {
          segments = 0;
        }
      }
      const bool fits = rest == 0 && !is_negative;
      for (uint8_t i = 0; i < field.width; i++) {
        write_segments(field.first + i, fits ? digits[i] : _segments('-'));
      }
    }
  };


  /**
   * @brief The settings of a Matrix.
   *
   * Modules are connected in different ways.  The README explains how to find the correct
   * settings.
   **/
  // [max7219_matrix_config]
  struct MatrixConfig {
    AnyPin select;  // CS, LOAD
    /// @brief The number of 8x8 modules, side by side.
    uint8_t count = 1;
    /// @brief Is the first module (the one which is connected to the avr) on the right
    /// side?
    bool first_is_right = false;
    /// @brief How the leds are connected in every module.
    bool mirror_x = false;
    bool mirror_y = false;
    bool swap_xy = false;
    /// @brief 0 - 15
    uint8_t brightness = 7;
    uint32_t max_frequency = 10000000;
  };
  // [max7219_matrix_config]

  /**
   * @brief 8x8 led matrices, which are used as one wide display.  Has only static functions.
   *
   * The functions only change a copy in RAM (8 bytes for every module), until show() is
   * executed.
   *
   * @tparam config The settings.  See MatrixConfig.
   **/
  template <MatrixConfig config>
  class Matrix {
    typedef _Chain<config.select, config.count, config.max_frequency> Chain;

    /// @brief The bytes in the order in which the chips need them.
    static inline constinit uint8_t pixels[config.count][8] = {};

    /// @brief Calls f with the byte and the mask of a pixel.
    static auto at(uint8_t x, uint8_t y, auto f) {
      uint8_t module = x / 8;
      if (config.first_is_right) module = config.count - 1 - module;
      uint8_t column = x % 8;
      uint8_t row = y;
      if (config.mirror_x) column = 7 - column;
      if (config.mirror_y) row = 7 - row;
      if (config.swap_xy) std::swap(column, row);
      return f(pixels[module][row], uint8_t(0x80 >> column));
    }

  public:
    static constexpr uint8_t width = config.count * 8;
    static constexpr uint8_t height = 8;

    /// @brief Removes everything and turns the display on.  Already sends data: initialize
    /// other spi devices before.
    static void init() {
      clear();
      Chain::init(8, config.brightness);
    }

    /// @brief 0 - 15
    static void set_brightness(uint8_t brightness) { Chain::set_brightness(brightness); }

    static void turn_on() { Chain::turn_on(true); }

    /// @brief The content is not lost, and can be changed.
    static void turn_off() { Chain::turn_on(false); }

    /// @brief Everything becomes visible.
    static void show() {
      for (uint8_t row = 0; row < 8; row++) {
        Chain::write_all(Chain::digit(row), [=](uint8_t module) { return pixels[module][row]; });
      }
    }

    static void clear() {
      for (auto& module : pixels) for (uint8_t& row : module) row = 0;
    }

    /// @brief Changes one pixel.  0, 0 is the upper left corner.  Pixels outside of the
    /// display are ignored.
    static void set(uint8_t x, uint8_t y, bool is_on = true) {
      if (x >= width || y >= height) return;
      at(x, y, [=](uint8_t& row, uint8_t mask) {
        if (is_on) row |= mask;
        else row &= ~mask;
      });
    }

    [[nodiscard]] static bool get(uint8_t x, uint8_t y) {
      if (x >= width || y >= height) return false;
      return at(x, y, [](uint8_t& row, uint8_t mask) -> bool { return row & mask; });
    }

    /**
     * @brief Copies a picture with 8x8 pixels.
     *
     * @param x The position of the left column.  The picture may be partly outside of the
     * display.  This makes it easy to scroll.
     * @param y The position of the upper row.
     * @param rows Every byte is one row.  Bit 7 is on the left side.
     **/
    static void draw(int16_t x, int8_t y, const uint8_t (&rows)[8]) {
      for (uint8_t row = 0; row < 8; row++) {
        for (uint8_t column = 0; column < 8; column++) {
          const int16_t to_x = x + column;
          const int16_t to_y = y + row;
          if (to_x < 0 || to_x >= width || to_y < 0) continue;
          set(to_x, to_y, rows[row] & (0x80 >> column));
        }
      }
    }
  };
}
