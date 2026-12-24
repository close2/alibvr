# Watchdog and power down


## Watchdog

Restarts the avr if your program hangs:

```C++
+++WATCHDOG_EX+++
```

* `enable(timeout)` starts the watchdog.
* `reset()` must be called before the time is over.
* `disable()`
* `restart()` restarts the avr immediately.
* `reset_cause()` tells you why the avr was started.

```C++
+++WATCHDOG_TIMEOUT+++
```

```C++
+++RESET_CAUSE+++
```

After a restart by the watchdog it is _still running_, with a timeout of 16 ms.  If your
program needs longer until the first `reset()`, the avr is restarted forever.  Including
`watchdog.h` prevents this: the watchdog is turned off before `main`.

`reset_cause()` is stored in the register `GPIOR2`.  Some boot loaders delete the
information.


## Power down

`ALIBVR_SLEEP_IF_IDLE` ([README_TASKS](README_TASKS.md#sleeping)) only stops the cpu.  In
power down everything is stopped, and the avr needs less than 1 µA:

```C++
+++POWER_EX+++
```

`power_down_for(timeout)` uses the watchdog to wake up.  You need `ALIBVR_IRQS();`,
because it is used with an irq.

`power_down_until(function)` waits for something else:

```C++
+++POWER_BUTTON+++
```

The function is tested after every irq.  This is the only correct way: if you test a
variable first and sleep afterwards, the irq might occur exactly in between, and the avr
sleeps forever.

Only those irqs wake the avr:

* pin changes, and `External` with `Edge::Low` ([README_PIN_IRQS](README_PIN_IRQS.md))
* the address of a [twi slave](README_TWI.md#the-avr-as-slave)
* the watchdog


## Rules

* The system clock and all timers stand still.  Tasks are executed later than
  expected.
* Call `flush()` of your [uart](README_UART.md) first.
* The adc is turned off, and on again afterwards.
* To reach less than 1 µA every input needs a defined state (a pull up is enough).


## What was tested?

Restarting, `reset_cause()` and `power_down_for()` are tested in the simulator, which
doesn't stop the timers.  Nothing has been tested on a real avr yet, and the current was
not measured: all numbers are from the datasheet.
