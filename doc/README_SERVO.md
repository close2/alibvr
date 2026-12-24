# Servos

Up to 8 servos with `Timer1`:

```C++
+++SERVO_EX+++
```

`set<Pin>(us)` sets the length of the pulse.  1500 is the center.  Most servos accept
1000 - 2000, many 500 - 2400.  `set<Pin>(0)` stops the pulses, and the servo doesn't
hold its position any longer.  This is also the state after `init()`.

If the number is calculated by your program use `set(number, us)`.  0 is the first
servo in the list.

```C++
+++SERVO_CONFIG+++
```


## How precise is it?

The pins are switched by an irq handler.  Whenever another irq handler is executed at
the same time (for instance the one of the system clock), the pulse gets a few µs longer
or shorter.  Most servos don't notice it.

If yours trembles, and two are enough: with [timers.h](README_TIMERS.md#pwm) the pins
are switched by the hardware.

`Timer1` can't be used for anything else.  This includes pwm on pins 9 and 10.


## What was tested?

The length of the pulses was measured in the simulator.  Nothing has been tested on a
real avr yet.
