# Calculating during compile time

[← Overview](README.md)

An avr can't divide.  Every division is a function call which needs hundreds
of cycles.  That's why alibvr tries to calculate as much as possible while
compiling.

There are four keywords which sound similar.  In short:

| Keyword | Used for | Meaning |
| ------- | -------- | ------- |
| `constexpr` | function | _may_ be calculated by the compiler |
| `constexpr` | variable | is a constant, and _is_ calculated by the compiler |
| `consteval` | function | _must_ be calculated by the compiler |
| `constinit` | variable | the _first_ value must be known by the compiler, but it may change later |
| `if constexpr` | statement | the compiler throws away the other branch |


## constexpr

`constexpr` exists since C++11, but a function was only allowed to have one
single `return` statement.  Since C++14 (nearly) everything is possible:
loops, `if`s and local variables.

This converts between milliseconds and clock units.  With C++11 the constants
in the first lines would have been separate recursive functions:

<!-- snippet: src/clock.h cpp_scale -->
```C++
template <uint64_t numerator, uint64_t denominator, Tick T>
constexpr uint32_t _scale(T value) {
  constexpr uint64_t divisor = std::gcd(numerator, denominator);
  constexpr uint64_t n = numerator / divisor;
  constexpr uint64_t d = denominator / divisor;
  constexpr uint64_t max_product = std::numeric_limits<T>::max() * n;
  if constexpr (max_product / n == std::numeric_limits<T>::max() &&
                max_product <= std::numeric_limits<uint32_t>::max()) {
    return value * static_cast<uint32_t>(n) / static_cast<uint32_t>(d);
  } else {
    return value * n / d;
  }
}
```
<!-- end snippet -->

`std::gcd` (the greatest common divisor) is an ordinary function with a loop
inside.  At 8 MHz and a prescaler of 64 the factor is 8'000'000 / 64'000,
which it reduces to 125 / 1.  If the result fits into 32 bits, the expensive
64 bit version isn't used.

The old function for variables calculated `F_CPU / 1000 / 64` first, which was
rounded down.  At 1 MHz it converted 1000 ms to 15000 instead of 15625 units.


## consteval

A `constexpr` function is only _guaranteed_ to be calculated by the compiler
if the result is needed as a constant.  In every other case the optimizer
decides.  Compile with `-O0` or `-Og` to debug something and there might be
a 64 bit division in your program.

`consteval` removes this doubt.  The compiler has to calculate the result or
stop with an error:

<!-- snippet: src/clock.h cpp_ms_to_units -->
```C++
template <uint32_t time, ClockSelect prescale = alibvr::internal::clock_prescale::Prescale>
consteval uint32_t ms_to_units() {
  return _scale<F_CPU, 1000 * uint64_t(prescale)>(time);
}
```
<!-- end snippet -->

This is the difference between the two versions, in a program which
only writes the result into a register:

| Code | Flash |
| ---- | ----: |
| `ms_to_units<100>()` | 334 |
| `ms_to_units(variable)` with `uint8_t` | 372 |
| `ms_to_units(variable)` with `uint16_t` | 376 |

(334 bytes are nearly completely the clock, the interrupt table and the
startup code.)

Because the result is a constant, the compiler can also warn you if it
doesn't fit into your variable.  With the option `-Werror` this doesn't
compile:

```C++
uint8_t f(uint8_t) { return ms_to_units<100>(); }
// error: conversion from 'uint32_t' to 'uint8_t' changes value from '12500' to '212'
```

**Why is it `ms_to_units<100>()` and not `ms_to_units(100)`?**  Arguments of a
`consteval` function are not constants _inside_ of the function, although all
of them are known.  Template arguments are.  `_scale` uses `if constexpr`, and
this only works with constants.  alibvr could offer `ms_to_units(100)` as well,
but this name is already used by the (deprecated) version for variables.


## constinit

Global variables with a constructor are initialized by code which runs before
`main`.  Often the compiler can calculate the value itself, and there is no
code.  Often.

`constinit` guarantees it.  If the first value isn't a constant you get an
error.  In contrast to `constexpr` the variable may be modified:

<!-- snippet: src/clock.h cpp_inline_variable -->
```C++
inline constinit uint8_t _overflows[7] = {};
```
<!-- end snippet -->

Those are the 7 bytes which count the overflows of `Timer0`.  An interrupt
handler modifies them, so they can't be `constexpr`.

This does not only save flash.  The order in which global variables of
different `.cpp` files are initialized is undefined.  With `constinit` there is
no order: the value is already there when the program starts.

`constinit` is also useful for static variables _inside_ of functions.  If the
first value isn't a constant, the compiler needs a second variable to remember
if it has already been initialized, and must check it with every call.  With
`constinit` this can't happen by accident.  In `tasks.h` every task has such
variables:

```C++
static constinit clock_t start = 0;
```


## if constexpr

If you remember only one thing from this page, remember this one.

A normal `if` compiles both branches, even if the condition is a constant.
Both must be valid for all template arguments.  With C++11 you had to write a
second function (or a second class) for the special case.

`if constexpr` ignores the branch which isn't used:

<!-- snippet: src/ports.h cpp_reg -->
```C++
template <Port port, IOReg io>
inline volatile uint8_t& _reg() {
  if constexpr (io == IOReg::DDRx) {
    if constexpr (port == Port::B) return DDRB;
    else if constexpr (port == Port::C) return DDRC;
    else return DDRD;
  } else if constexpr (io == IOReg::PORTx) {
    if constexpr (port == Port::B) return PORTB;
    else if constexpr (port == Port::C) return PORTC;
    else return PORTD;
  } else {
    if constexpr (port == Port::B) return PINB;
    else if constexpr (port == Port::C) return PINC;
    else return PIND;
  }
}
```
<!-- end snippet -->

This is one function, but `_reg<Port::B, IOReg::DDRx>()` only contains
`return DDRB;`.

The old library had four separate implementations to read the clock, for
`uint8_t`, `uint16_t`, `uint32_t` and `uint64_t`.  Three of them were written in
assembler.  Now there is one:

<!-- snippet: src/clock.h cpp_now -->
```C++
template <Tick T>
[[nodiscard]] inline T now() {
  if constexpr (sizeof(T) == 1) {
    return TCNT0;
  } else {
    struct { uint8_t counter; uint8_t overflows[sizeof(T) - 1]; } bytes;
    bool overflow_pending;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
      __builtin_memcpy(bytes.overflows, _overflows, sizeof(T) - 1);
      bytes.counter = TCNT0;
      // The timer might have overflowed, but the irq handler couldn't run
      // yet, because irqs are disabled.  If the counter is still 255 it
      // overflowed after we have read the counter.
      overflow_pending = (TIFR0 & _BV(TOV0)) && bytes.counter != 0xFF;
    }
    const T units = std::bit_cast<T>(bytes);
    return overflow_pending ? units + 256 : units;
  }
}
```
<!-- end snippet -->

For `uint8_t` the first branch is used and everything else doesn't exist.
It doesn't even have to be correct:  `overflows[sizeof(T) - 1]` would be an
array of size 0.

Two details:

* The `else` is important.  Code _after_ an `if constexpr` with a `return` is
  still compiled.
* The ignored branch is only skipped completely if the condition depends on a
  template argument.  In a normal function both branches must be valid.


## static_assert

Exists since C++11.  Since C++17 the message is optional.

As functions like `duration_passed` are `constexpr`, they can be tested
without an avr and without a simulator.  If one of those lines is wrong the
program doesn't compile:

<!-- snippet: doc/code/src/cpp20_examples.cpp ex_static_assert -->
```C++
static_assert(clock::ms_to_units<1000>() == 125'000);  // 8 MHz / 64
static_assert(clock::duration_passed<uint8_t>(250, 4, 9));  // 250 → 4 are 10 units
```
<!-- end snippet -->

(`125'000` is the same as `125000`.  The `'` is ignored and allowed since
C++14.)

`static_assert` is the best place for a readable error message.  That's why
the library still uses it, although [concepts](templates.md#concepts) could
often do the same check.  Only `static_assert` can explain what to do:

```
error: static assertion failed: A task must be a function `void f(T)` or `T f(T)`,
where T is uint8_t, uint16_t, uint32_t or uint64_t.
```
