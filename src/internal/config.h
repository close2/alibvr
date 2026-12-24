#pragma once

/**
 * @file
 *
 * @brief Included by every other header.  Checks the requirements of the
 * library, so that you get one readable error message instead of hundreds.
 **/

#if __cplusplus < 202002L
#  error "alibvr needs C++20.  Compile with -std=c++20 (avr-gcc 14 is the tested version)."
#endif

#if !__has_include(<concepts>)
#  error "alibvr needs the C++ standard library headers.  Run `git submodule update --init` and add -I path/to/alibvr/third_party/avr-libstdcpp/include"
#endif
