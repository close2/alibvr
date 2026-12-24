#pragma once

#include <stdint.h>
#include <avr/pgmspace.h>

#include "internal/config.h"
#include "internal/meta.h"

/**
 * @file
 *
 * @brief Converts numbers and strings to single characters.
 *
 * Used by everything which can print text.  For instance uart::Uart::print().
 *
 * @snippet{trimleft} uart_examples.cpp uart_print
 *
 * Normal strings ("...") are copied to RAM when the avr starts.  Add _flash
 * to keep a string in the flash: `"Hello"_flash`
 **/

namespace alibvr::text {

  /// @brief A string which is stored in the flash.  See operator""_flash.
  struct FlashString {
    const char* chars;
  };

  /// @brief A string which can be used as template argument.
  // [cpp_literal]
  template <unsigned size>
  struct Literal {
    char chars[size] = {};

    consteval Literal(const char (&text)[size]) {
      for (unsigned i = 0; i < size; i++) chars[i] = text[i];
    }
  };

  template <Literal text>
  inline constexpr auto _in_flash PROGMEM = text;
  // [cpp_literal]

  /// @brief Prints a number in hexadecimal notation.  `Hex(uint8_t(10))` is "0A"
  template <typename T>
  struct Hex {
    T value;
  };
  template <typename T>
  Hex(T) -> Hex<T>;

  /// @brief Everything which can be printed as a number.  Includes uint8_t,
  /// but not char.
  template <typename T>
  concept Number = std::integral<T> && !std::same_as<T, char> && !std::same_as<T, bool>;

  // put is a function which prints a single char.

  template <auto put>
  inline void print(char c) { put(c); }

  template <auto put>
  void print(const char* text) {
    while (const char c = *text++) put(c);
  }

  template <auto put>
  void print(FlashString text) {
    while (const char c = pgm_read_byte(text.chars++)) put(c);
  }

  template <auto put, typename T>
  void _print_unsigned(T n) {
    // The last digit is calculated first.
    char digits[std::numeric_limits<T>::digits10 + 1];
    uint8_t length = 0;
    do {
      digits[length++] = '0' + n % 10;
      n /= 10;
    } while (n != 0);
    while (length != 0) put(digits[--length]);
  }

  template <auto put, Number T>
  inline void print(T n) {
    // Small types share the code for 16 bits.
    typedef std::conditional_t<sizeof(T) <= 2, uint16_t, std::make_unsigned_t<T>> unsigned_t;
    unsigned_t absolute = n;
    if constexpr (std::is_signed_v<T>) {
      if (n < 0) {
        put('-');
        absolute = -absolute;
      }
    }
    _print_unsigned<put>(absolute);
  }

  template <auto put, typename T>
  void print(Hex<T> n) {
    for (int8_t shift = sizeof(T) * 8 - 4; shift >= 0; shift -= 4) {
      const uint8_t digit = (n.value >> shift) & 0xF;
      put(digit < 10 ? '0' + digit : 'A' - 10 + digit);
    }
  }
}

/// @brief `"Hello"_flash` is a string which doesn't need any RAM.
// [cpp_flash_operator]
template <alibvr::text::Literal text>
consteval alibvr::text::FlashString operator""_flash() {
  return {alibvr::text::_in_flash<text>.chars};
}
// [cpp_flash_operator]
