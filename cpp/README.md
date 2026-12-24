# Modern C++ in alibvr

These pages explain the C++ features used in this library.  They are
written for somebody who knows C++11 templates, but hasn't followed what
C++14, C++17 and C++20 have added.

Every page starts with a problem alibvr had, shows how it was solved in
C++11, and then how it is solved now.  The code is not invented for the
documentation: it is copied out of the library (or out of
[doc/code/src](../doc/code/src)) by a script, and compiled by the tests.

## Pages

1. [Calculating during compile time](compile_time.md):
   `constexpr`, `consteval`, `constinit`, `if constexpr`, `static_assert`
2. [Templates](templates.md):
   concepts, `requires`, fold expressions, `index_sequence`, `auto` template
   arguments, structs and strings as template arguments, lambdas
3. [Header only libraries](headers.md):
   `inline` variables, nested namespaces, one definition rule
4. [Types, memory and attributes](types.md):
   templated conversion operators, `using enum`, `<=>`, `std::bit_cast`, `std::atomic`,
   `[[nodiscard]]`, `[[no_unique_address]]`,... and `volatile`
5. [The standard library on an avr](standard_library.md):
   what is free, what is expensive, and what doesn't work
6. [How tasks and irqs are registered](registration.md):
   uses nearly everything from the other pages.  Read it last.

If you only have ten minutes read about [`if constexpr`](compile_time.md#if-constexpr),
[fold expressions](templates.md#fold-expressions) and
[concepts](templates.md#concepts).  Those three replaced most of the old code.

## Which feature is used where?

| Feature | Since | Replaces | Example in |
| ------- | ----- | -------- | ---------- |
| [`if constexpr`](compile_time.md#if-constexpr) | C++17 | overloads and specialisations for special cases | `ports.h`: `_reg` |
| [`consteval`](compile_time.md#consteval) | C++20 | hoping that the optimizer does it | `clock.h`: `ms_to_units` |
| [`constinit`](compile_time.md#constinit) | C++20 | hoping that there is no startup code | `clock.h`: `_overflows` |
| [Concepts, `requires`](templates.md#concepts) | C++20 | `static_assert` inside of functions, `enable_if` | `ports.h`: `_IoBit` |
| [Fold expressions](templates.md#fold-expressions) | C++17 | recursive templates | `irqs.h`, `ports.h`, `tasks.h` |
| [`std::index_sequence`](templates.md#index_sequence) | C++14 | lists written by hand or by a script | `tasks.h`: `_exec_all` |
| [`auto` template arguments](templates.md#auto-template-arguments) | C++17 | one template for every function type | `tasks.h`: `Task` |
| [Structs as template arguments](templates.md#structs-as-template-arguments) | C++20 | long lists of template arguments | `timers.h`, `uart.h`, `adc.h`: `Config` |
| [Strings as template arguments](templates.md#strings-as-template-arguments) | C++20 | the macro `PSTR` | `text.h`: `_flash` |
| [Lambdas as constants](templates.md#lambdas) | C++17 / C++20 | a named function for one line of code | `ALIBVR_TASK([]...)` |
| [`inline` variables](headers.md#inline-variables) | C++17 | static template members | `clock.h`: `Clock` |
| [Nested namespaces](headers.md#nested-namespaces) | C++17 | macros creating namespace names | everywhere |
| [Templated conversion](types.md#templated-conversion-operators) | C++11 | one operator for every type | `clock.h`: `_Clock` |
| [`using enum`](types.md#enum-class) | C++20 | writing the name of the `enum` again and again | `onewire.h`: `pull_down` |
| [`<=>`](types.md#comparing-with-) | C++20 | writing `<`, `<=`, `>`, `>=`, `==` and `!=` | `ds3231.h`: `DateTime` |
| [`std::bit_cast`](types.md#stdbit_cast) | C++20 | `union`s and pointer casts | `clock.h`: `now` |
| [`std::atomic`](types.md#stdatomic) | C++11 | the correct order of lines and hope | `buffer.h` |
| [`std::optional`](standard_library.md#stdoptional) | C++17 | magic values like 0xFF | `uart.h`: `read` |
| [`std::span`](standard_library.md#stdspan) | C++20 | a pointer and a size | `spi.h`, `twi.h` |
| [`std::endian`](types.md#stdendian) | C++20 | a `bool` | `twi.h`: `Device` |
| [Returning objects without copying](types.md#objects-which-clean-up) | C++17 | "please don't forget to call `end()`" | `spi.h`: `select` |
| [`[[no_unique_address]]`](types.md#no_unique_address) | C++20 | arrays with size 0 | `buffer.h`: `markers` |
| [`[[nodiscard]]`, `[[deprecated]]`,...](types.md#other-attributes) | C++14 / 17 | `__attribute__` | `clock.h` |

## What does it cost on the avr?

Nothing.  All of those features are resolved by the compiler.

Those are the examples in [doc/code/src](../doc/code/src), compiled with the
same compiler (avr-gcc 14.2, `-Os`).  The C++11 version is the last commit
before the change:

| Example | Flash C++11 | Flash C++20 | RAM C++11 | RAM C++20 |
| ------- | ----------: | ----------: | --------: | --------: |
| example_led | 138 | 138 | 0 | 0 |
| ports_simple1 | 168 | 170 | 0 | 0 |
| example_adc | 270 | 258 | 0 | 0 |
| adc_irq | 262 | 258 | 0 | 0 |
| adc_2_irqs | 384 | 356 | 0 | 0 |
| adc_examples | 770 | 734 | 0 | 0 |
| clock_examples | 470 | 464 | 7 | 7 |
| example_clock_reaction | 364 | 414 | 7 | 7 |
| example_tasks | 520 | 436 | 24 | 11 |
| task_examples | 710 | 664 | 33 | 22 |
| testCt | 466 | 440 | 21 | 12 |

The only example which became noticeably bigger is `example_clock_reaction`.
This has nothing to do with C++20: reading the clock could return a wrong
value if it overflowed while irqs were disabled.  Avoiding this needs a few
instructions.

The number of lines of code (without comments and empty lines) in `ports.h`
went down from 576 to 313.  The 25 generated files
`register_irq_task_*.h` are not needed any longer.

The cost is on your PC:  you need a recent avr-gcc and compiling one file
takes a few tenths of a second longer, because of the standard library
headers.
