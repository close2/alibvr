# System clock

When `clock.h` is included `Timer0` is used as system clock.

This system clock is also used in some other parts of `alibvr`,
where `clock.h` is then automatically included.

The `Timer0` prescaler is set to clkIO/64 and global irqs are enabled before `main`
starts.  If you don't want this, compile everything with `-DALIBVR_NO_GLOBAL_IRQ` and call
`sei()` yourself.  (A `#define` in one of your files isn't enough:  the clock is started by
every `.cpp` file which includes `clock.h`.)

See the [doxygen](http://close2.github.io/alibvr/doxygen/html/namespacealibvr_1_1clock.html)
documentation for more details.


## Usage

The constant `alibvr::clock::Clock` can be converted to `uint8_t`,
`uint16_t`, `uint32_t` and `uint64_t`.

The returned values are the clkIO ticks divided by 64 since the avr has
been started and are named "units" in `alibvr`.

<!-- snippet: doc/code/src/clock_examples.cpp clock_basic -->
```C++
uint32_t previous = Clock;
while (!duration_passed(previous, ms_to_units<5000>()));
```
<!-- end snippet -->


The type of `previous` must be able to store the duration.  `ms_to_units<5000>()` is
625'000 at 8 MHz:  this is too much for `uint16_t`.  Compiling fails in this case.

An `uint16_t` is faster and smaller, and can be used for up to 262 ms at 16 MHz, 524 ms
at 8 MHz and 4.2 s at 1 MHz.  An `uint8_t` is only useful for about one ms.


### Conversion to and from ms or µs

Functions to convert "units" to and from ms or µs are provided:
<!-- snippet: doc/code/src/clock_examples.cpp clock_conversion -->
```C++
// If the type is too small the compiler will warn us.
const uint16_t durationInUnits = ms_to_units<200>();
const uint8_t duration2InUnits = us_to_units<900>();
const uint8_t durationConvToMs = units_to_ms<50>();
const uint32_t durationConvToUs = units_to_us<10000>();

uint16_t clockStart = Clock;
// Do something we want to measure.
uint16_t clockEnd = Clock;
uint16_t measured = clockEnd - clockStart;

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
uint16_t measuredTimeInMs = units_to_ms(measured);
uint32_t measuredTimeInUs = units_to_us(measured);

// userMs and userUs might come from rs232.
// If code size and calculation speed doesn't matter to you
// using the deprecated function is perfectly fine.
uint32_t userMsToUnits = ms_to_units(userMs); // userMs might come from rs232
uint32_t userUsToUnits = us_to_units(userUs); // userUs might come from rs232
#pragma GCC diagnostic pop
```
<!-- end snippet -->

Versions accepting variable input are deprecated as they usually need
divisions.  As the avr doesn't provide hardware division the compiled
code is slow and big.

The deprecation does not mean that I will remove the code in a future
version!

The template versions are always calculated during compile time.  (They are
[consteval](cpp/compile_time.md#consteval).)


### Calculate if duration has passed

To find out if a time duration has passed two functions are provided:

<!-- snippet: doc/code/src/clock_examples.cpp clock_duration -->
```C++
previous = Clock;
while (!duration_passed(previous, ms_to_units<5000>()));

// The simpler version above is equivalent to
// duration_passed(previous, now<uint32_t>(), ...);

previous = Clock;
for (;;) {
  uint32_t current = Clock;
  if (duration_passed(previous, current, ms_to_units<150>())) Led1::PORT = 1;
  if (duration_passed(previous, current, ms_to_units<220>())) Led2::PORT = 1;
  if (duration_passed(previous, current, ms_to_units<270>())) {
    Led1::PORT = 0;   // Led1 has been on for 270-150 = 120ms
    Led2::PORT = 0;   // Led2 has been on for 270-220 =  50ms
    // Start again: Led1 will turn on again in 150ms; Led2 in 220ms.
    previous = Clock;
  }
}
```
<!-- end snippet -->

The simpler version will always use the current system clock.  By
getting the system clock once and passing it to the more complex
version, you may be a little faster.


### Calculate if a clock value has been reached.

These functions are only necessary because system clock values may
wrap.  Only when the clock types are big enough to never wrap
(`uint64_t`) can we be sure that earlier clock values are also smaller
clock values.  `uint64_t` versions are partially optimized and possibly
ignore arguments as wrapping can not occur.

These functions take wrapping into account.

The simpler version will always fetch the current system clock and use
the retrieved value for comparison.  Because of possible wrapping this
function will only work correctly if the time difference between the
call to the function and `target_clock` is below the values listed
below.

| `target_clock` | 1 MHz | 8 MHz | 16 MHz |
| --- | --- | --- | --- |
| `uint8_t` | 8.2 ms | 1.0 ms | 0.5 ms |
| `uint16_t` | 2.1 s | 0.26 s | 0.13 s |
| `uint32_t` | 38 hours | 4.8 hours | 2.4 hours |
| `uint64_t` | 18'700'000 years | 2'300'000 years | 1'200'000 years |

**The compiler can't warn you if the type is too small.**  Use `uint32_t` if you are not
sure:  with `uint16_t` the following example would wait for the wrong time at 8 MHz.

<!-- snippet: doc/code/src/clock_examples.cpp clock_reached1 -->
```C++
uint32_t target_clock = now<uint32_t>() + ms_to_units<1000>();
while (!clock_reached(target_clock)) {}
```
<!-- end snippet -->

The more complete version of `clock_reached` expects two additional
values:
* the `previous_clock`.  Only when the system clock is no longer between
  `previous_clock` and `target_clock` has `target_clock` been reached.
* a `clock` value.  Usually the current system clock.  Getting the
  current system clock value is cheap but not free.
  Retrieving the system clock once and reusing it for different
  comparison can improve performance slightly.  (probably less than 10
  assembler instructions for every clock retrieval)

This function will only work correctly if the time difference between
`previous_clock` and `clock` is kept below the limits listed below:

| `target_clock` | 1 MHz | 8 MHz | 16 MHz |
| --- | --- | --- | --- |
| `uint8_t` | 16.4 ms | 2.0 ms | 1.0 ms |
| `uint16_t` | 4.2 s | 0.52 s | 0.26 s |
| `uint32_t` | 76 hours | 9.5 hours | 4.8 hours |
| `uint64_t` | 37'400'000 years | 4'700'000 years | 2'300'000 years |

<!-- snippet: doc/code/src/clock_examples.cpp clock_reached2 -->
```C++
uint32_t previous_clock = Clock;
uint32_t next_clock = previous_clock + ms_to_units<3000>();
while (!clock_reached(now<uint32_t>(), previous_clock, next_clock)) {}
```
<!-- end snippet -->


## Accuracy

* The precision is one unit: 4 µs at 16 MHz, 8 µs at 8 MHz and 64 µs at 1 MHz.
* The clock is as accurate as the clock of your avr:  the internal oscillator might be 10%
  too fast or too slow.
* If irqs are disabled for longer than 256 units (1 ms at 16 MHz) an overflow of `Timer0`
  is lost, and the clock is slow.
* The clock stands still during [power down](README_WATCHDOG.md).


## What was tested

The clock was tested in a simulator with 1, 8, 16 and 20 MHz:  that it never decreases, even
if irqs are disabled while `Timer0` overflows, the carry through all 7 bytes, the conversions and
the examples of this page.  It hasn't been tested on a real avr since it was converted to C++20.
