# LCD

For text displays with an HD44780 or a compatible controller, which is nearly every
display with 16 pins.

```C++
+++LCD_EX+++
```

| Display | Connected with |
| ------- | -------------- |
| D7 - D4 | any pins, see `DataPins` |
| D3 - D0 | not connected |
| E, RS | any pins |
| R/W | GND |

If the 4 data pins are neighbours on the same port and in the correct order, the
program becomes a little bit smaller.


## Settings

```C++
+++LCD_CONFIG+++
```


## Functions

* `print(...)` accepts the same arguments as [`Uart::print`](README_UART.md#sending).
  There are no line breaks.
* `write(byte)` shows a single character.
* `move_to(column, row)`: the first character is 0, 0.
* `clear()`
* `turn_on(show_cursor, blink)` and `turn_off()`
* `define_character(code, rows)` creates one of 8 characters:

```C++
+++LCD_CHARACTER+++
```

All functions wait until the display is ready: about 50 µs for every character, 2 ms
for `clear()`, and 60 ms for `init()`.  To avoid flickering, overwrite text instead of
using `clear()`.


## What was tested?

Tested in the simulator with a simulated display.  Nothing has been tested with a real
display yet.
