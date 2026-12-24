# Servos

Up to 8 servos with `Timer1`:

<!-- snippet: doc/code/src/example_servo.cpp servo_ex -->
```C++
using namespace alibvr;

typedef servo::Servos<{}, PIN_D4, PIN_D7, PIN_B0> Servos;
ALIBVR_SERVOS(Servos);

uint32_t move(uint32_t) {
  static bool left = false;
  left = !left;
  Servos::set<PIN_D4>(left ? 1000 : 2000);  // in us
  return clock::ms_to_units<2000>();
}
ALIBVR_TASK(move);

int main() {
  Servos::init();
  Servos::set<PIN_D7>(1500);
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

`set<Pin>(us)` sets the length of the pulse.  1500 is the center.  Most servos accept
1000 - 2000, many 500 - 2400.  `set<Pin>(0)` stops the pulses, and the servo doesn't
hold its position any longer.  This is also the state after `init()`.

If the number is calculated by your program use `set(number, us)`.  0 is the first
servo in the list.

<!-- snippet: src/servo.h servo_config -->
```C++
struct Config {
  /// @brief The time between two pulses of the same servo.
  uint16_t period_us = 20000;
  /// @brief Shorter and longer pulses are not possible.  All pulses together must
  /// fit into the period.
  uint16_t min_us = 500;
  uint16_t max_us = 2400;
};
```
<!-- end snippet -->


## How precise is it?

The pins are switched by an irq handler.  Whenever another irq handler is executed at
the same time (for instance the one of the system clock), the pulse gets a few µs longer
or shorter.  Most servos don't notice it.

If irqs are disabled for longer, the current pulse gets longer by this time.  The next ones start
later, but have the correct length.

If yours trembles, and two are enough: with [timers.h](README_TIMERS.md#pwm) the pins
are switched by the hardware.

`Timer1` can't be used for anything else.  This includes pwm on pins 9 and 10.


## What was tested?

The length of the pulses was measured in the simulator, also while irqs are disabled for some
time.  Nothing has been tested on a
real avr yet.
