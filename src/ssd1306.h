#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/pgmspace.h>

#include "text.h"
#include "twi.h"
#include "internal/config.h"
#include "internal/font_5x7.h"
#include "internal/meta.h"

#include <span>


/**
 * @file
 *
 * @brief Text on small oled displays with an SSD1306 or SH1106 controller (I2C).
 *
 * @snippet{trimleft} example_ssd1306.cpp ssd1306_ex
 *
 * The avr doesn't store a copy of the picture (this would need 1024 bytes).  Text
 * and images are sent immediately, and replace what was there before.
 **/

/**
 * @brief Code for oled displays is in this namespace.
 **/
namespace alibvr::ssd1306 {

  enum class Controller : uint8_t {
    /// @brief Most displays with 0.91" and 0.96".
    SSD1306,
    /// @brief Most displays with 1.3".
    SH1106
  };

  /// @brief The settings of a display.  The width is always 128 pixels.
  // [ssd1306_config]
  struct Config {
    /// @brief 64 or 32 pixels.
    uint8_t height = 64;
    Controller controller = Controller::SSD1306;
    /// @brief 0x3C or 0x3D.  Some displays are labeled with 0x78 or 0x7A,
    /// which includes the read / write bit.
    uint8_t address = 0x3C;
    /// @brief Turns the picture by 180 degrees.
    bool upside_down = false;
  };
  // [ssd1306_config]

  /**
   * @brief A picture.  Create it with image().
   *
   * Every byte contains 8 pixels below each other.  Bit 0 is at the top.
   **/
  template <uint8_t width, uint8_t height>
  struct Image {
    uint8_t bytes[(height + 7) / 8][width] = {};
  };

  /**
   * @brief Draw an image with text: spaces and '.' are dark, everything else is
   * bright.
   *
   * Every argument is one row.  All of them must have the same length.
   **/
  template <unsigned size, typename... Rows>
  consteval auto image(const char (&first)[size], const Rows&... others) {
    static_assert(size > 1 && size <= 129, "An image is 1 - 128 pixels wide.");
    static_assert(((sizeof(Rows) == size) && ...), "All rows must have the same length.");
    static_assert(sizeof...(Rows) < 64, "An image can't have more than 64 rows.");
    Image<size - 1, 1 + sizeof...(Rows)> result;
    uint8_t y = 0;
    for (const char* row : {&first[0], &others[0]...}) {
      for (uint8_t x = 0; x < size - 1; x++) {
        if (row[x] != ' ' && row[x] != '.') result.bytes[y / 8][x] |= 1 << (y % 8);
      }
      y++;
    }
    return result;
  }

  /**
   * @brief A display.  Has only static functions.
   *
   * It is divided into rows with 8 pixels.  A character is 6 pixels wide: there are
   * 21 columns, and 8 rows (or 4, if the height is 32).
   *
   * Only init() tells you if the display answers.  All other functions ignore
   * errors.
   *
   * @tparam Bus The twi::Master.
   * @tparam config The settings.  See Config.
   **/
  template <typename Bus, Config config = {}>
  class Display {
    static_assert(config.height == 64 || config.height == 32, "The height must be 64 or 32.");
    static_assert(config.address == 0x3C || config.address == 0x3D,
                  "The address must be 0x3C or 0x3D (without the read / write bit).");

    static constexpr bool is_sh1106 = config.controller == Controller::SH1106;

    // The first byte of a transmission
    static constexpr uint8_t commands = 0x00;
    static constexpr uint8_t data = 0x40;

    static constexpr uint8_t glyph_width = alibvr::internal::font_5x7::width;

    /// @brief The next character is printed here.
    static inline constinit uint8_t x = 0;
    static inline constinit uint8_t row = 0;

    static alibvr::twi::Result send(std::span<const uint8_t> bytes) {
      return Bus::write(config.address, bytes);
    }
    static void ignore(alibvr::twi::Result) {}

    /// @brief Only this addressing mode exists in both controllers.  x is
    /// incremented by the display, the row isn't.
    static void set_address(uint8_t column, uint8_t page) {
      // The SH1106 has 132 columns.  The first and last two are not visible.
      if constexpr (is_sh1106) column += 2;
      const uint8_t bytes[] = {commands, uint8_t(0xB0 | page), uint8_t(column & 0xF),
                               uint8_t(0x10 | column >> 4)};
      ignore(send(bytes));
    }

    /// @brief Doubles every bit: 0b0101 -> 0b00110011
    static uint8_t stretch(uint8_t bits) {
      uint8_t result = 0;
      for (uint8_t mask = 0b11; mask != 0; mask <<= 2) {
        if (bits & 1) result |= mask;
        bits >>= 1;
      }
      return result;
    }

    /// @brief Returns true if there is something to print.
    static bool is_printable(uint8_t c, uint8_t line_height) {
      if (c == '\n') {
        x = 0;
        if (row < rows) row += line_height;
        set_address(x, row & 7);
        return false;
      }
      if (alibvr::internal::font_5x7::_is_prefix(c)) return false;
      return row < rows;
    }

    static void put(char character) {
      const uint8_t c = character;
      if (!is_printable(c, 1) || x > width - glyph_width - 1) return;
      uint8_t bytes[1 + glyph_width + 1];
      bytes[0] = data;
      memcpy_P(bytes + 1, alibvr::internal::font_5x7::glyph(c), glyph_width);
      bytes[1 + glyph_width] = 0;
      ignore(send(bytes));
      x += glyph_width + 1;
    }

    static void put_big(char character) {
      const uint8_t c = character;
      constexpr uint8_t size = 2 * (glyph_width + 1);
      if (!is_printable(c, 2) || x > width - size) return;
      const uint8_t* glyph = alibvr::internal::font_5x7::glyph(c);
      for (uint8_t half = 0; half < 2 && row + half < rows; half++) {
        uint8_t bytes[1 + size] = {data};
        for (uint8_t i = 0; i < glyph_width; i++) {
          const uint8_t column = pgm_read_byte(glyph + i);
          bytes[1 + 2 * i] = bytes[2 + 2 * i] = stretch(half ? column >> 4 : column & 0xF);
        }
        set_address(x, row + half);
        ignore(send(bytes));
      }
      x += size;
      set_address(x, row);  // print() continues here
    }

    /// @brief The display adds 1 to x after every byte.
    static void clear_until_end(uint8_t first) {
      constexpr uint8_t size = 16;
      uint8_t bytes[1 + size] = {data};
      for (uint8_t left = width - first; left != 0;) {
        const uint8_t count = left < size ? left : size;
        ignore(send({bytes, uint8_t(count + 1)}));
        left -= count;
      }
    }

    // The default of all other settings is ok.
    static constexpr uint8_t setup[] PROGMEM = {
      commands,
      0xAE,                                                     // Turn off
      0xD5, 0x80,                                               // Clock
      0xA8, config.height - 1,                                  // Multiplex ratio
      0xD3, 0x00,                                               // Vertical offset
      0x40,                                                     // First line of the memory
      uint8_t(is_sh1106 ? 0xAD : 0x8D), uint8_t(is_sh1106 ? 0x8B : 0x14),  // Charge pump
      uint8_t(config.upside_down ? 0xA0 : 0xA1),                // Horizontal direction
      uint8_t(config.upside_down ? 0xC0 : 0xC8),                // Vertical direction
      0xDA, uint8_t(config.height == 64 ? 0x12 : 0x02),         // How the rows are connected
      0xD9, 0xF1,                                               // Precharge for the charge pump
      0xA4, 0xA6,                                               // Show the memory, not inverted
      // Only the SSD1306: page addressing.  (This is the default, but the avr might have
      // been restarted without the display.)  Must be the last one.
      0x20, 0x02
    };

  public:
    static constexpr uint8_t width = 128;
    static constexpr uint8_t height = config.height;
    /// @brief The size in characters.
    static constexpr uint8_t columns = width / (glyph_width + 1);
    static constexpr uint8_t rows = height / 8;

    /**
     * @brief Configures, clears and turns on the display.
     *
     * The Bus must already be initialized.  Returns Result::NoDevice if there is no
     * display with this address.
     **/
    static alibvr::twi::Result init() {
      constexpr uint8_t size = sizeof(setup) - (is_sh1106 ? 2 : 0);
      uint8_t bytes[size];
      memcpy_P(bytes, setup, size);
      const auto result = send(bytes);
      if (result != alibvr::twi::Result::Ok) return result;
      set_contrast(0x7F);
      clear();
      turn_on();
      return result;
    }

    /// @brief Sends a command.  See the datasheet of the controller.
    static void command(auto... command_bytes) {
      const uint8_t bytes[] = {commands, uint8_t(command_bytes)...};
      ignore(send(bytes));
    }

    /// @brief Removes everything, and moves to the start.
    static void clear() {
      for (uint8_t i = 0; i < rows; i++) {
        set_address(0, i);
        clear_until_end(0);
      }
      move_to(0, 0);
    }

    /// @brief Removes everything between the current position and the end of the
    /// row.  The position isn't changed.
    static void clear_rest() {
      if (row >= rows) return;
      clear_until_end(x);
      set_address(x, row);
    }

    /// @brief Continue at this character (0 - 20, 0 - 7).  The first one is 0, 0.
    static void move_to(uint8_t column, uint8_t new_row) {
      if (column > columns) column = columns;
      x = column * (glyph_width + 1);
      row = new_row;
      set_address(x, row & 7);
    }

    /**
     * @brief Shows text and numbers.  See uart::Uart::print() for the possible
     * arguments.
     *
     * '\n' moves to the start of the next row.  Everything which doesn't fit into
     * a row or the display is ignored.
     *
     * Besides ASCII there are ° µ ä ö ü Ä Ö Ü ß (only in strings).
     **/
    static void print(auto... values) {
      (alibvr::text::print<put>(values), ...);
    }

    /// @brief Every character needs the space of 2 x 2 normal ones.
    static void print_big(auto... values) {
      (alibvr::text::print<put_big>(values), ...);
    }

    /**
     * @brief Shows an image, which is stored in the flash (`PROGMEM`).
     *
     * If the height isn't a multiple of 8, the pixels below it are cleared.  Pixels
     * outside of the display are ignored.
     *
     * Call move_to() before you continue to print.
     *
     * @param left The first column in pixels (0 - 127).
     * @param top The first row (0 - 7).  A row has 8 pixels.
     * @param image Created with ssd1306::image().
     **/
    template <uint8_t image_width, uint8_t image_height>
    static void draw(uint8_t left, uint8_t top, const Image<image_width, image_height>& image) {
      if (left >= width) return;
      const uint8_t visible = image_width < width - left ? image_width : width - left;
      for (const auto& image_row : image.bytes) {
        if (top >= rows) return;
        set_address(left, top++);
        constexpr uint8_t size = 16;
        uint8_t bytes[1 + size] = {data};
        for (uint8_t i = 0; i < visible;) {
          uint8_t count = 0;
          while (count < size && i < visible) bytes[++count] = pgm_read_byte(&image_row[i++]);
          ignore(send({bytes, uint8_t(count + 1)}));
        }
      }
    }

    /// @brief The display is on after init().
    static void turn_on() { command(0xAF); }

    /// @brief Needs nearly no current.  The content is not lost.
    static void turn_off() { command(0xAE); }

    /// @brief The brightness: 0 - 255.
    static void set_contrast(uint8_t value) { command(0x81, value); }

    /// @brief Dark text on a bright display.
    static void set_inverted(bool is_inverted) { command(is_inverted ? 0xA7 : 0xA6); }
  };
}
