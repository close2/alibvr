# Stepper motors

<!-- snippet: doc/code/src/example_stepper.cpp stepper_ex -->
```C++
using namespace alibvr;

// A driver with step and direction (A4988, DRV8825,...).
typedef stepper::StepDirection<{
  .step = PIN_D4(), .direction = PIN_D5(), .max_speed = 1000, .acceleration = 2000
}> Table;

typedef stepper::Motors<{}, Table> Motors;
ALIBVR_STEPPER(Motors);

int main() {
  Motors::init();
  for (;;) {
    Table::move_to(1600);
    while (Table::is_moving());
    Table::move_to(0);
    while (Table::is_moving());
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The motors move in the background, one timer irq controls all of them.  They accelerate
and slow down with a constant acceleration.


## Which motors?

`StepDirection` is for drivers with a step and a direction input: A4988, DRV8825,
TMC2208,...

<!-- snippet: src/stepper.h stepper_step_direction -->
```C++
struct StepDirectionConfig {
  AnyPin step;
  AnyPin direction;
  /// @brief Not necessary.  The motor has power while this pin is low.
  AnyPin enable = {};
  /// @brief The direction pin is low for higher positions.
  bool reverse = false;

  /// @brief In steps per second.
  uint16_t max_speed = 500;
  /// @brief In steps per second².  1000: after 0.5 s the speed is 500.
  uint32_t acceleration = 1000;
  /// @brief Turn off the power after the motor has stopped for this time.  0: never.
  /// It can then be moved by hand.
  uint16_t release_after_ms = 0;

  /// @brief The minimum length of a pulse.  A4988: 1, DRV8825: 2.
  uint8_t pulse_us = 2;
};
```
<!-- end snippet -->

Such drivers usually have pins to select smaller steps (microsteps).  Connect them with
VCC or GND.  With 1/16 steps a normal motor needs 3200 steps for one turn, and the
numbers for `max_speed` and `acceleration` must be 16 times as big as well.

`FourWires` is for 4 transistors, like the ULN2003 board of the small and cheap 28BYJ-48:

<!-- snippet: src/stepper.h stepper_four_wires -->
```C++
struct FourWiresConfig {
  /// @brief In the order in which the coils must be switched on.
  AnyPin in1;
  AnyPin in2;
  AnyPin in3;
  AnyPin in4;
  /// @brief Half steps: twice as many steps, and quieter.  Full steps are stronger.
  bool half_steps = true;
  bool reverse = false;

  /// @brief The same as in StepDirectionConfig.
  uint16_t max_speed = 500;
  uint32_t acceleration = 1000;
  uint16_t release_after_ms = 0;
};
```
<!-- end snippet -->

The 28BYJ-48 needs about 4096 half steps for one turn.  Without load it reaches about
500 - 1000 half steps per second.  If a motor only vibrates, either exchange two of the
wires or use a lower speed and acceleration.

Up to 8 motors are possible:

<!-- snippet: doc/code/src/stepper_examples.cpp stepper_two -->
```C++
// The small motor with the ULN2003 board: 4096 half steps are one turn.
typedef stepper::FourWires<{
  .in1 = PIN_B0(), .in2 = PIN_B1(), .in3 = PIN_B2(), .in4 = PIN_B3(),
  .max_speed = 700, .acceleration = 700,
  .release_after_ms = 200  // no current (and no force) while it isn't needed
}> Pointer;

typedef stepper::StepDirection<{
  .step = PIN_D4(), .direction = PIN_D5(), .enable = PIN_D6(),
  .max_speed = 2000, .acceleration = 5000
}> Belt;

typedef stepper::Motors<{.timer = 1}, Pointer, Belt> Motors;
ALIBVR_STEPPER(Motors);
```
<!-- end snippet -->


## Moving

Positions are counted in steps, and may be negative.  The first one is 0.

| Function | |
| -------- | - |
| `move_to(position)` | Starts to move, and doesn't wait. |
| `move_by(steps)` | Changes the target.  `move_by(100); move_by(100);` is 200 steps. |
| `is_moving()` | Also available for `Motors`: is at least one of them moving? |
| `position()` | The current position. |
| `set_position(position)` | The current position gets another number.  Nothing moves. |
| `stop()` | Slows down and stops.  Use `is_moving()` to find out when. |
| `emergency_stop()` | Stops immediately.  A fast motor doesn't follow, and `position()` is then wrong. |
| `set_enabled(false)` | Turns the power off.  Not possible together with `release_after_ms`. |

You may change the target while the motor is moving.  If necessary it slows down, and
comes back.

`Motors::turn_off()` stops everything immediately, turns the power of all motors off, and also the
timer.  `init()` turns it on again.

The avr doesn't know the position of the motor after a reset.  This is usually solved with
a switch:

<!-- snippet: doc/code/src/stepper_examples.cpp stepper_home -->
```C++
// Moves until the switch (between D7 and GND) is closed.  This is position 0.
void find_home() {
  PIN_D7::setToInput(ports::PullUp::On);
  Belt::move_by(-100000);
  while (PIN_D7::PIN && Belt::is_moving());
  Belt::set_position(0);  // the position of the switch
  Belt::stop();
  while (Belt::is_moving());
  Belt::move_to(0);  // back from where it has stopped
}
```
<!-- end snippet -->


## How fast?

The timer irq is executed `tick_frequency` times per second, and a motor can make a step
at every second tick:

<!-- snippet: src/stepper.h stepper_config -->
```C++
struct Config {
  /// @brief 1 or 2.  The timer can't be used for anything else.
  uint8_t timer = 2;
  /// @brief In Hz.  Motors can't be faster than half of it.  8 MHz: 10000, 16 MHz: 20000.
  uint32_t tick_frequency = F_CPU / 800;
};
```
<!-- end snippet -->

| F_CPU | `tick_frequency` | Highest `max_speed` |
| ----- | ---------------- | ------------------- |
| 1 MHz | 1250 | 625 |
| 8 MHz | 10000 | 5000 |
| 16 MHz | 20000 | 10000 |

This is a compromise.  The irq handler needs about 140 cycles, and 50 for every moving
motor (at most 400 with one motor, and 520 with three).  With the default settings one
motor needs a quarter of the time of the avr.  With one or two motors a `tick_frequency`
of `F_CPU / 500` is still possible.

If you don't need fast motors reduce it:  `Motors<{.tick_frequency = 2000}, ...>`.

* Steps are only possible at a tick.  At a high speed the time between two steps
  therefore isn't always the same: with 10000 ticks per second, a motor with 4000 steps
  per second makes a step after 2 or 3 ticks.  The average is correct.  For quiet motors
  `max_speed` should be much lower than the `tick_frequency`.
* The real `max_speed` is up to 3% lower than your setting, the acceleration up to 12%.
  Below 100 steps per second it is less precise, up to 7%.  A lower `tick_frequency` helps.
* If other irq handlers (or disabled irqs) need longer than one tick, a tick is lost and
  the motor gets slower, but no steps are lost.


## Which timer?

`Timer2` is the default.  Use `.timer = 1` if you need its pwm pins or
[infrared](README_INFRARED.md).  `Timer1` is also used by [servos](README_SERVO.md).
Using a timer twice is an error.


## Rules

* `ALIBVR_STEPPER(Motors)` registers the irq handler.
* The motors of one `Motors` class must be different.
* Never connect a motor directly with the avr, and never disconnect a motor from its
  driver while it has power.


## What was tested?

Simulated motors count the steps, and verify every signal: length of the pulses, setup and
hold time of the direction (with the times of the DRV8825, which are longer than those of
the A4988), and the order of the coils.  The time of every step was compared with the
formula for constant acceleration.  Nothing has been tested with a real motor yet.
