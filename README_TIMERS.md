# Timers and PWM

<!-- snippet: doc/code/src/example_pwm.cpp timer_ex_pwm -->
```C++
using namespace alibvr::timers;

typedef Timer<2, {
  .mode = Mode::FastPwm,
  .prescale = ClockSelect::Clock64,
  .output_a = Output::NonInverting  // PIN_OC2A
}> Dimmer;

// Makes the led brighter and darker again.
uint16_t fade(uint16_t) {
  static uint8_t brightness = 0;
  static int8_t step = 1;
  brightness += step;
  if (brightness == 0 || brightness == Dimmer::top) step = -step;
  Dimmer::A::set(brightness);
  return alibvr::clock::ms_to_units<4>();
}
ALIBVR_TASK(fade);

int main() {
  Dimmer::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

A timer is a class with only static functions: `Timer<number, {...}>`.
`init()` configures the timer and its pins, and starts it.

`timers.h` doesn't start the system clock, and doesn't need it.


## Which timer?

| Timer | Counts to | Pin of unit A | Pin of unit B | |
| ----- | --------- | ------------- | ------------- | - |
| 0 | 255 | `PIN_OC0A` (6) | `PIN_OC0B` (5) | Shared with the system clock |
| 1 | 65535 | `PIN_OC1A` (9) | `PIN_OC1B` (10) | |
| 2 | 255 | `PIN_OC2A` (11) | `PIN_OC2B` (3) | |

Some subsystems need a complete timer.  Using it twice is an error:

| Subsystem | Timer |
| --------- | ----- |
| [System clock](README_CLOCK.md) | 0 |
| [Servos](README_SERVO.md) | 1 |
| [Input capture](README_INPUT_CAPTURE.md) | 1 |
| [Stepper motors](README_STEPPER.md) | 2, or 1 with `.timer = 1` |
| [Infrared sender](README_INFRARED.md) | 2 (the receiver doesn't need any) |

`Timer0` is always used by the [system clock](README_CLOCK.md).  The clock
doesn't care if pins are switched on and off, so `Timer0` can still be used for
pwm with the default settings.  At 8 MHz the frequency is 488 Hz:

<!-- snippet: doc/code/src/timer_examples.cpp timer_clock_pwm -->
```C++
// Timer0 is shared with the system clock.  Only possible without any frequency.
typedef Timer<0, {.mode = Mode::FastPwm, .output_a = Output::NonInverting}> Fan;
```
<!-- end snippet -->

`ALIBVR_SLEEP_IF_IDLE()` needs unit B of `Timer0`.  Using both is an error.
Unit A is still available.  Pauses shorter than 256 units may then be up to 256
units too long, because the timer delays changes of unit B in this mode.


## Settings

The names in `Config` are the names of the settings.  Only list those you want to
change, in this order:

<!-- snippet: src/timers.h timer_config -->
```C++
struct Config {
  Mode mode = Mode::Normal;

  /// @brief In Hz.  Calculates the best prescale and top.
  uint32_t frequency = 0;

  ClockSelect prescale = ClockSelect::Clock64;
  /// @brief The highest value of the counter.  0 is the maximum.
  uint16_t top = 0;

  Output output_a = Output::Disconnected;
  Output output_b = Output::Disconnected;

  /// @brief Executed in the irq handler if the counter reaches the value of
  /// the unit.  In mode Ctc task_a is executed once in every period.
  Task task_a = nullptr;
  Task task_b = nullptr;
  /// @brief Executed in the irq handler if the counter overflows.
  Task task_overflow = nullptr;
};
```
<!-- end snippet -->

<!-- snippet: src/timers.h timer_modes -->
```C++
enum class Mode : uint8_t {
  /// @brief Counts from 0 to the maximum, and starts again.
  Normal,
  /// @brief "Clear timer on compare match":  counts from 0 to top.
  /// Use this to execute a task regularly.
  Ctc,
  /// @brief The output is switched on at 0 and off at the value of the unit.
  FastPwm,
  /// @brief Counts up and down.  Half the frequency of FastPwm, but pulses
  /// are symmetric.  Recommended for motors.
  PhaseCorrectPwm,
  /// @brief The same as PhaseCorrectPwm, but the frequency may be changed
  /// while the timer is running.  Only Timer1.
  PhaseAndFrequencyCorrectPwm
};
```
<!-- end snippet -->

<!-- snippet: src/timers.h timer_outputs -->
```C++
enum class Output : uint8_t {
  Disconnected = 0,
  // Normal and Ctc:
  Toggle = 1,
  ClearOnMatch = 2,
  SetOnMatch = 3,
  // Pwm:
  NonInverting = 2,  // set(max) is always on
  Inverting = 3      // set(max) is always off
};
```
<!-- end snippet -->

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

`us_to_ticks` converts a time to a value for `set`.  (It also knows that the phase correct modes
count up and down, and only need half of it.)  This controls two servos:

<!-- snippet: doc/code/src/timer_examples.cpp timer_servo -->
```C++
// Servos expect a pulse of 1 - 2 ms, 50 times per second.
typedef Timer<1, {
  .mode = Mode::FastPwm,
  .frequency = 50,
  .output_a = Output::NonInverting,  // PIN_OC1A
  .output_b = Output::NonInverting   // PIN_OC1B
}> Servos;

void center_servos() {
  Servos::A::set(Servos::us_to_ticks<1500>());
  Servos::B::set(Servos::us_to_ticks<1500>());
}
```
<!-- end snippet -->

If you have more, use [servo.h](README_SERVO.md).


## Regular tasks

If `ALIBVR_TASK` isn't precise enough, let a timer execute your function:

<!-- snippet: doc/code/src/timer_examples.cpp timer_task -->
```C++
// Executed exactly 1000 times per second.
void every_ms() { PIN_C1::toggle(); }

typedef Timer<2, {.mode = Mode::Ctc, .frequency = 1000, .task_a = every_ms}> Ticker;
ALIBVR_TIMER(Ticker);
```
<!-- end snippet -->

The timer must be registered with `ALIBVR_TIMER`, and the interrupt handlers have
to be generated after your main (`ALIBVR_IRQS();`).  If you forget it, linking
fails.

`every_ms` is executed in the irq handler.  Keep it short, and make variables
which are shared with your program `volatile`.

In mode `Ctc` `task_a` is executed once in every period, and `task_b` when the
counter has reached the value of unit B.  `task_overflow` is for the other
modes.


### Without an additional timer

`Timer0` is needed by the [system clock](README_CLOCK.md), but its two units are
still available.  Such a task sets the time of its next execution itself:

<!-- snippet: doc/code/src/timer_mini_task.cpp timer_mini_task -->
```C++
void flash();  // The timer needs the function, and the function the timer.
typedef timers::Timer<0, {.task_a = flash}> Mini;
ALIBVR_TIMER(Mini);

// 200 us on, 800 us off
void flash() {
  const bool on = !PIN_C1::PORT;
  PIN_C1::PORT = on;
  Mini::A::set(Mini::A::get() + (on ? Mini::us_to_ticks<200>() : Mini::us_to_ticks<800>()));
}
```
<!-- end snippet -->

The longest pause is 255 ticks: 1 ms at 16 MHz, 2 ms at 8 MHz, 16 ms at 1 MHz.  Unit B is used by
`ALIBVR_SLEEP_IF_IDLE`.


## Other functions

* `stop()` and `start()`
* `counter()` and `set_counter(value)`
* `set_top(value)` changes the period in mode `Ctc`, for instance to play a
  melody.


## What was tested?

The simulator tests check the registers of all modes against the
datasheet, and the frequency of tasks.  The pulses of the servo example were
measured in the simulator as well.  It doesn't support the phase correct modes, only their
registers were tested.  Nothing has been tested
on a real avr yet.
