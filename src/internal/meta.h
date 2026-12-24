#pragma once

#include <stdint.h>

#include "config.h"

// The standard library headers which are used at compile time.  None of
// them adds anything to the binary.
#include <bit>          // std::bit_cast
#include <concepts>     // std::same_as
#include <limits>       // std::numeric_limits
#include <numeric>      // std::gcd
#include <type_traits>  // std::is_same_v
#include <utility>      // std::index_sequence

/**
 * @file
 *
 * @brief Small compile time helpers.
 **/

/// @brief Everything in here may change at any time.
namespace alibvr::internal {

  // [cpp_tick_concept]
  /// @brief The types which may be used for clock values.
  template <typename T>
  concept Tick = std::same_as<T, uint8_t> || std::same_as<T, uint16_t> ||
                 std::same_as<T, uint32_t> || std::same_as<T, uint64_t>;
  // [cpp_tick_concept]

  template <auto value>
  struct Constant {};

  /// @brief Is the function pointer f not a nullptr?
  ///
  /// `f != nullptr` isn't a constant expression if f is an instance of a
  /// function template: on an avr a function could be stored at address 0.
  /// (See -fdelete-null-pointer-checks.)
  // [cpp_is_set]
  template <auto f>
  inline constexpr bool is_set = !std::same_as<Constant<f>, Constant<decltype(f)(nullptr)>>;
  // [cpp_is_set]
}

// [cpp_here]
namespace alibvr::internal {
  namespace {
    /// @brief A different type in every .cpp file.
    ///
    /// Tasks and irq tasks are numbered with `__COUNTER__`, which starts
    /// at 0 in every .cpp file.  Adding this type to the number makes
    /// sure, that number 0 of a.cpp isn't mixed up with number 0 of b.cpp.
    struct here;
  }
}
// [cpp_here]

/**
 * @brief Linking fails if nothing defines the symbol `name` (a string).
 *
 * The name is the error message.  In quotes it may contain spaces.
 *
 * The reference is stored in a section which isn't copied to the avr.
 * ("R" = retain:  otherwise -Wl,--gc-sections would remove the check.)
 **/
// [cpp_link_check]
#define _ALIBVR_LINK_CHECK(name) \
  asm(".pushsection .alibvr.checks,\"R\",@progbits\n\t" \
      ".word \"" name "\"\n\t" \
      ".popsection")
// [cpp_link_check]

/**
 * @brief Defines the symbol for _ALIBVR_LINK_CHECK.  Doesn't generate any code.
 *
 * It might be defined several times:  the compiler may duplicate the code
 * (.ifndef), or there is more than one object file (.weak).
 **/
// [cpp_link_check_ok]
#define _ALIBVR_LINK_CHECK_OK(name) \
  asm volatile(".ifndef \"" name "\"\n\t" \
               ".weak \"" name "\"\n\t" \
               ".set \"" name "\", 0\n\t" \
               ".endif")
// [cpp_link_check_ok]

/// @brief The file and the line of a registration, as error message.
#define _ALIBVR_MUST_BE_ABOVE(line, name) \
  "line " #line " of " __FILE_NAME__ " must be above " name
