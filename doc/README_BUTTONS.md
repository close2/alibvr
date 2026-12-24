# Buttons and keypads

```C++
+++BUTTON_EX+++
```

The contacts of a button bounce: pressing it once creates many short pulses.
All pins are therefore read every 5 ms, and a button must have the same state for
`debounce_ms` before anything happens.

`buttons.h` uses the [system clock](README_CLOCK.md) and
[tasks](README_TASKS.md).  No irqs or timers are needed for the buttons
themselves.  All your functions are executed by `ALIBVR_EXEC_TASKS`, and not in
an irq handler: you may do whatever you want, and don't need `volatile`.


## Settings

Only list those you want to change, in this order:

```C++
+++BUTTON_CONFIG+++
```

`is_pressed()` returns the current state (without bouncing).

`on_click` and `on_long_press` belong together: a button has either been clicked
or was pressed for a long time.  `on_press` and `on_release` are always
executed.

You may use the same function for more than one setting:

```C++
+++BUTTON_REPEAT+++
```


## Keypads

If there are many buttons, connect them as a matrix.  12 buttons need 7 pins:

```C++
+++BUTTON_MATRIX+++
```

The rows are switched to GND one after the other, the internal pull ups of the
columns are used.  No other parts are necessary.  But without a diode for every
button only two buttons can be pressed at the same time: with three a fourth one
might appear.

```C++
+++MATRIX_CONFIG+++
```


## Registration

All buttons and matrices are registered together, above `ALIBVR_EXEC_TASKS`:

```C++
+++BUTTON_REGISTER+++
```

If you call `init()` of a button which isn't registered, linking fails with
`undefined reference to ALIBVR_BUTTONS_is_missing_for_port_2_bit_4` (port 0
is B, 1 is C and 2 is D).


## Together with sleeping

Works with [`ALIBVR_SLEEP_IF_IDLE`](README_TASKS.md#sleeping): the avr wakes up
every 5 ms to read the pins.


## What was tested?

Buttons and a keypad are tested in the simulator, including bouncing contacts.  Nothing has been tested on a real avr yet.
