# Timers and PWM

```C++
+++TIMER_EX_PWM+++
```

A timer is a class with only static functions: `Timer<number, Config{...}>`.
`init()` configures the timer and its pins, and starts it.

`timers.h` doesn't start the system clock, and doesn't need it.


## Which timer?

| Timer | Counts to | Pin of unit A | Pin of unit B | |
| ----- | --------- | ------------- | ------------- | - |
| 0 | 255 | `PIN_OC0A` (6) | `PIN_OC0B` (5) | Shared with the system clock |
| 1 | 65535 | `PIN_OC1A` (9) | `PIN_OC1B` (10) | |
| 2 | 255 | `PIN_OC2A` (11) | `PIN_OC2B` (3) | |

`Timer0` is always used by the [system clock](README_CLOCK.md).  The clock
doesn't care if pins are switched on and off, so `Timer0` can still be used for
pwm with the default settings.  At 8 MHz the frequency is 488 Hz:

```C++
+++TIMER_CLOCK_PWM+++
```

`ALIBVR_SLEEP_IF_IDLE()` needs unit B of `Timer0`.  Using both is an error.
Unit A is still available.  Pauses shorter than 256 units may then be up to 256
units too long, because the timer delays changes of unit B in this mode.


## Settings

The names in `Config` are the names of the settings.  Only list those you want to
change, in this order:

```C++
+++TIMER_CONFIG+++
```

```C++
+++TIMER_MODES+++
```

```C++
+++TIMER_OUTPUTS+++
```

Impossible combinations don't compile, and the error message explains the
reason.


### Frequency

Most of the time you want a certain frequency.  Set `frequency` and the
compiler searches for the best prescale and `top`.  If the timer can't be that
slow, you get an error.

The result is rounded: check `MyTimer::prescale` and `MyTimer::top` if the
frequency must be exact.

With `Output::Toggle` the pin changes once in every period.  The frequency on the
pin is therefore only half of `frequency`.

`Timer0` and `Timer2` need the register of unit A to store the period.  Their
unit A can't be used for a pin in pwm modes if you choose a frequency (or `top`).
`Timer1` has an extra register for it.


## Pwm

`MyTimer::A::set(value)` and `MyTimer::B::set(value)` set how long the pin is on.
`MyTimer::top` is the maximum: `MyTimer::A::set(MyTimer::top / 2)` is 50%.

In mode `FastPwm` the pin is on for `value + 1` ticks: `set(0)` still creates a
very short pulse.  To turn an led really off use `MyTimer::A::disconnect()`, which
gives the pin back to `PORT`, and later `MyTimer::A::connect()`.

`us_to_ticks` converts a time to a value for `set`.  This controls two servos:

```C++
+++TIMER_SERVO+++
```

If you have more, use [servo.h](README_SERVO.md).


## Regular tasks

If `ALIBVR_TASK` isn't precise enough, let a timer execute your function:

```C++
+++TIMER_TASK+++
```

The timer must be registered with `ALIBVR_TIMER`, and the interrupt handlers have
to be generated after your main (`+++TIMER_IRQS+++`).  If you forget it, linking
fails.

`every_ms` is executed in the irq handler.  Keep it short, and make variables
which are shared with your program `volatile`.

In mode `Ctc` `task_a` is executed once in every period, and `task_b` when the
counter has reached the value of unit B.  `task_overflow` is for the other
modes.


### Without an additional timer

`Timer0` is needed by the [system clock](README_CLOCK.md), but its two units are
still available.  Such a task sets the time of its next execution itself:

```C++
+++TIMER_MINI_TASK+++
```

The longest pause is 255 ticks: 2 ms at 8 MHz, 16 ms at 1 MHz.  Unit B is used by
`ALIBVR_SLEEP_IF_IDLE`.


## Other functions

* `stop()` and `start()`
* `counter()` and `set_counter(value)`
* `set_top(value)` changes the period in mode `Ctc`, for instance to play a
  melody.


## What was tested?

The simulator tests check the registers of all modes against the
datasheet, and the frequency of tasks.  The pulses of the servo example were
measured in the simulator as well (1501 µs every 20 ms).  Nothing has been tested
on a real avr yet.
