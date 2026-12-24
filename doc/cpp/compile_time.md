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

```C++
+++CPP_SCALE+++
```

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

```C++
+++CPP_MS_TO_UNITS+++
```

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

```C++
+++CPP_INLINE_VARIABLE+++
```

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

```C++
+++CPP_REG+++
```

This is one function, but `_reg<Port::B, IOReg::DDRx>()` only contains
`return DDRB;`.

The old library had four separate implementations to read the clock, for
`uint8_t`, `uint16_t`, `uint32_t` and `uint64_t`.  Three of them were written in
assembler.  Now there is one:

```C++
+++CPP_NOW+++
```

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

```C++
+++EX_STATIC_ASSERT+++
```

(`125'000` is the same as `125000`.  The `'` is ignored and allowed since
C++14.)

`static_assert` is the best place for a readable error message.  That's why
the library still uses it, although [concepts](templates.md#concepts) could
often do the same check.  Only `static_assert` can explain what to do:

```
error: static assertion failed: A task must be a function `void f(T)` or `T f(T)`,
where T is uint8_t, uint16_t, uint32_t or uint64_t.
```
