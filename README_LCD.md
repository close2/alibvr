# LCD

For text displays with an HD44780 or a compatible controller, which is nearly every
display with 16 pins.

<!-- snippet: doc/code/src/example_lcd.cpp lcd_ex -->
```C++
using namespace alibvr;

typedef lcd::Lcd<{
  .columns = 16,
  .rows = 2,
  .d7 = PIN_C3(),
  .d6 = PIN_C2(),
  .d5 = PIN_C1(),
  .d4 = PIN_C0(),
  .enable = PIN_C4(),
  .register_select = PIN_C5()
}> Display;

uint32_t show_seconds(uint32_t) {
  static uint16_t seconds = 0;
  Display::move_to(0, 1);
  Display::print(seconds++, " s"_flash);
  return clock::ms_to_units<1000>();
}
ALIBVR_TASK(show_seconds);

int main() {
  Display::init();
  Display::print("Hello"_flash);
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

| Display | Connected with |
| ------- | -------------- |
| D7 - D4 | any pins: `.d7` - `.d4` |
| D3 - D0 | not connected |
| E | any pin: `.enable` |
| RS | any pin: `.register_select` |
| R/W | GND |

If the 4 data pins are neighbours on the same port and in the correct order, the
program becomes a little bit smaller.


## Settings

<!-- snippet: src/lcd.h lcd_config -->
```C++
struct Config {
  uint8_t columns = 16;
  uint8_t rows = 2;

  AnyPin d7;
  AnyPin d6;
  AnyPin d5;
  AnyPin d4;
  AnyPin enable;           // E
  AnyPin register_select;  // RS
};
```
<!-- end snippet -->


All 6 pins must be set.  Irq handlers may use other pins of the same ports.

Some displays with 16 x 1 characters internally have two rows with 8: use `.columns = 8,
.rows = 2`, and `move_to(0, 1)` for the right half.


If your display has a small board with only 4 pins (I2C) on its back, use this
[recipe](README_I2C_RECIPES.md#lcd-with-backpack).


## Functions

* `print(...)` accepts the same arguments as [`Uart::print`](README_UART.md#sending).
  There are no line breaks.
* `write(byte)` shows a single character.
* `move_to(column, row)`: the first character is 0, 0.
* `clear()`
* `turn_on(show_cursor, blink)` and `turn_off()`
* `define_character(code, rows)` creates one of 8 characters:

<!-- snippet: doc/code/src/lcd_examples.cpp lcd_character -->
```C++
void show_temperature(int8_t celsius) {
  static constexpr uint8_t thermometer[8] = {
    0b00100,
    0b01010,
    0b01010,
    0b01110,
    0b11111,
    0b11111,
    0b01110,
    0b00000
  };
  Display::define_character(1, thermometer);
  Display::move_to(0, 0);
  Display::print(char(1), ' ', celsius, "\xDF" "C"_flash);  // DF is the degree sign
}
```
<!-- end snippet -->

All functions wait until the display is ready: about 60 µs for every character, 2.5 ms
for `clear()`, and 60 ms for `init()`.  To avoid flickering, overwrite text instead of
using `clear()`.


## What was tested?

Tested in the simulator with a simulated display.  Nothing has been tested with a real
display yet.
