#pragma once

#include <stdint.h>

#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Prints integers as decimal numbers.
 *
 * Sensors return integers in a small unit (for instance 0.1 °C), because
 * floating point numbers need a lot of flash.  `text::decimal<1>(215)` is
 * "21.5".
 *
 * @snippet{trimleft} ds18b20_examples.cpp decimal_print
 **/

namespace alibvr::text {

  /// @brief The result of decimal().  Can be used like a normal string.
  template <uint8_t size>
  struct Decimal {
    char chars[size] = {};
    uint8_t first = size - 1;

    constexpr operator const char*() const { return chars + first; }
  };

  /**
   * @brief Converts value / 10^digits to text.
   *
   * @tparam digits The number of digits behind the decimal point.
   **/
  template <uint8_t digits, std::integral T>
  constexpr auto decimal(T value) {
    static_assert(digits > 0, "Print the number directly.");
    // Small types share the code for 16 bits.
    typedef std::conditional_t<sizeof(T) <= 2, uint16_t, std::make_unsigned_t<T>> unsigned_t;
    constexpr uint8_t max_digits = std::numeric_limits<unsigned_t>::digits10 + 1;
    // '-', a 0 in front of the point, '.' and the end of the string
    Decimal<(max_digits > digits ? max_digits : digits) + 4> result;

    unsigned_t rest = value;
    if (value < 0) rest = -rest;
    uint8_t count = 0;
    do {  // The last digit is calculated first.
      if (count == digits) result.chars[--result.first] = '.';
      result.chars[--result.first] = '0' + rest % 10;
      rest /= 10;
      count++;
    } while (rest != 0 || count <= digits);
    if (value < 0) result.chars[--result.first] = '-';
    return result;
  }
}
