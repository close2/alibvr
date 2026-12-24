# MAX7219: 7-segment displays and led matrices

The MAX7219 (and the MAX7221) controls up to 64 leds.  Common modules have 8 digits with 7
segments, or 8x8 leds.

<!-- snippet: doc/code/src/example_max7219.cpp max7219_ex -->
```C++
using namespace alibvr;

typedef max7219::Digits<{.select = PIN_B2()}> Display;

int main() {
  Display::init();
  Display::print("t "_flash);
  for (int16_t temperature = -55;; temperature++) {
    // -5.5 at the right side
    Display::print_number<{.first = 2, .width = 6, .decimals = 1}>(temperature);
    _delay_ms(100);
  }
}
```
<!-- end snippet -->


## Connection

| Module | Connected with |
| ------ | -------------- |
| CLK | `PIN_SCK` (13, B5) |
| DIN | `PIN_MOSI` (11, B3).  Every other module: DOUT of the previous one |
| CS, LOAD | any pin (`.select`) |
| VCC | 5 V.  3.3 V are not enough |

The pins of the [hardware spi](README_SPI.md) are used.  Several modules can be connected
in a row, and are used like one display.

Initialize other spi devices first, because `init()` already sends something.


## Digits

<!-- snippet: src/max7219.h max7219_digits_config -->
```C++
struct DigitsConfig {
  AnyPin select;  // CS, LOAD
  /// @brief The number of modules.
  uint8_t count = 1;
  /// @brief The number of digits of every module.  DIG0 is the right one.
  uint8_t digits = 8;
  /// @brief Is the first module (the one which is connected to the avr) on the right
  /// side?
  bool first_is_right = false;
  /// @brief 0 - 15
  uint8_t brightness = 7;
  uint32_t max_frequency = 10000000;
};
```
<!-- end snippet -->

The left digit has position 0.

* `print(...)` accepts the same arguments as [`Uart::print`](README_UART.md#sending).  A
  point doesn't need its own digit.  Letters are possible, but not all of them are easy to
  read.  K, M, V, W and X look strange.
* `move_to(position)`: `print` continues here.
* `clear()` removes everything.
* `print_number<{...}>(number)` shows a number at the right side of a field.  The rest of
  the field is cleared, so that nothing remains of the previous number.  If the number
  doesn't fit, only `-` are visible.
* `write_segments(position, segments)` controls single segments.

<!-- snippet: src/max7219.h max7219_field -->
```C++
struct Field {
  /// @brief The position of the left digit.
  uint8_t first = 0;
  /// @brief The number of digits.  A minus sign also needs one.
  uint8_t width = 8;
  /// @brief The number of digits behind the point:  with 2 the number 314 is
  /// shown as 3.14.
  uint8_t decimals = 0;
  bool leading_zeros = false;
};
```
<!-- end snippet -->

Fixed point numbers don't need `float`: store tenth of degrees, and use `.decimals = 1`.

<!-- snippet: doc/code/src/max7219_examples.cpp max7219_print -->
```C++
typedef max7219::Digits<{.select = PIN_B2(), .count = 2, .brightness = 3}> Digits;

void show_time(uint8_t hours, uint8_t minutes) {
  Digits::print_number<{.first = 0, .width = 2}>(hours);
  Digits::write_segments(2, 0b00000001);  // -
  Digits::print_number<{.first = 3, .width = 2, .leading_zeros = true}>(minutes);
}

void show_error(uint8_t code) {
  Digits::clear();
  Digits::print("Err. "_flash, code);
}
```
<!-- end snippet -->

Modules with 3 digits or less need a bigger resistor (RSET), because every digit is turned on
for a longer time.  See the datasheet.


## Matrix

<!-- snippet: doc/code/src/max7219_examples.cpp max7219_matrix -->
```C++
// 4 modules: 32 x 8 pixels
typedef max7219::Matrix<{.select = PIN_B1(), .count = 4}> Matrix;

constexpr uint8_t heart[8] = {
  0b01100110,
  0b11111111,
  0b11111111,
  0b11111111,
  0b01111110,
  0b00111100,
  0b00011000,
  0b00000000
};

// Moves a heart from the right to the left side.
void scroll() {
  for (int8_t x = Matrix::width; x > -8; x--) {
    Matrix::clear();
    Matrix::draw(x, 0, heart);
    Matrix::show();
    _delay_ms(50);
  }
}
```
<!-- end snippet -->

* `set(x, y)`, `set(x, y, false)` and `get(x, y)`: one pixel.  0, 0 is the upper left corner.
* `draw(x, y, picture)` copies 8x8 pixels.
* `clear()`
* `show()`: nothing is visible before.

The pixels are stored in RAM: 8 bytes for every module.

<!-- snippet: src/max7219.h max7219_matrix_config -->
```C++
struct MatrixConfig {
  AnyPin select;  // CS, LOAD
  /// @brief The number of 8x8 modules, side by side.
  uint8_t count = 1;
  /// @brief Is the first module (the one which is connected to the avr) on the right
  /// side?
  bool first_is_right = false;
  /// @brief How the leds are connected in every module.
  bool mirror_x = false;
  bool mirror_y = false;
  bool swap_xy = false;
  /// @brief 0 - 15
  uint8_t brightness = 7;
  uint32_t max_frequency = 10000000;
};
```
<!-- end snippet -->

Unfortunately the leds are connected in a different way in different modules.  Start with
the default values, and show this pattern:

<!-- snippet: doc/code/src/max7219_examples.cpp max7219_orientation -->
```C++
void find_orientation() {
  Matrix::clear();
  for (uint8_t x = 0; x < 6; x++) Matrix::set(x, 0);  // a long line
  for (uint8_t y = 0; y < 3; y++) Matrix::set(0, y);  // and a short one
  Matrix::show();
}
```
<!-- end snippet -->

It should look like this, in the upper left corner of the display:

```
■ ■ ■ ■ ■ ■ □ □
■ □ □ □ □ □ □ □
■ □ □ □ □ □ □ □
□ □ □ □ □ □ □ □
```

1. The long line is vertical: add `.swap_xy = true`
2. The short line is on the right side: `.mirror_x = true`
3. The long line is at the bottom: `.mirror_y = true`
4. The lines are at the right end of a row of modules: `.first_is_right = true`


## Both

* `set_brightness(0 - 15)`
* `turn_off()` and `turn_on()`.  The content isn't lost.
* If there is noise (for instance long cables) a chip might turn itself off, or show
  nonsense.  Execute `init()` from time to time.


## What was tested?

The simulator contains a row of 2 chips, which checks the spi settings, the length of every
transfer and the registers.  Nothing has been tested with real modules yet, so the
settings for the orientation of common modules aren't listed here.
