# Pin irqs

Execute a function as soon as an input changes:

```C++
+++PIN_IRQ_EX+++
```

Don't use this for buttons, because they bounce.  See
[README_BUTTONS](README_BUTTONS.md).

There are two kinds of irqs:

|           | `External`          | `Change`                            |
| --------- | ------------------- | ----------------------------------- |
| Pins      | `PIN_INT0` (2), `PIN_INT1` (3) | all                      |
| Condition | see below           | every change                        |
| Irqs      | one for every pin   | one for every port (B, C and D)     |
| Wakes from [power down](README_WATCHDOG.md) | only `Edge::Low` | yes  |


## External

```C++
+++PIN_IRQ_EDGES+++
```

## Change

Any number of pins.  The irq handler has to find out what has changed:

```C++
+++PIN_IRQ_CHANGE+++
```


## Rules

* `enable()` doesn't configure the pin.
* Changes before `enable()` are ignored.
* Variables which are used by the irq handler and your program must be
  `volatile`.  Reading something bigger than one byte needs an `ATOMIC_BLOCK`.
* Two `Change` classes on the same port share the irq: both functions are
  executed.


## What was tested?

`External` and `Change` are tested in the simulator, except for `Edge::Low` and
`Edge::Rising`.  Nothing has been tested on a real avr yet.
