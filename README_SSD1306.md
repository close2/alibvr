# Oled displays (SSD1306, SH1106)

Text on the small displays with 128 x 64 or 128 x 32 pixels, connected with
[I2C](README_TWI.md):

<!-- snippet: doc/code/src/example_ssd1306.cpp ssd1306_ex -->
```C++
using namespace alibvr;

typedef twi::Master<{.frequency = 400000}> Bus;
typedef ssd1306::Display<Bus> Oled;

int main() {
  Bus::init();
  if (Oled::init() != twi::Result::Ok) for (;;);  // no display
  Oled::print("Hello\nWorld");
  Oled::move_to(0, 3);  // column, row
  Oled::print_big(21, " °C");
  for (;;);
}
```
<!-- end snippet -->

There is no copy of the picture in the RAM (it would need half of it).  Everything is
sent immediately, and replaces what was there before.  You can't draw single pixels or
lines, but [images](#images).


## Settings

<!-- snippet: src/ssd1306.h ssd1306_config -->
```C++
struct Config {
  /// @brief 64 or 32 pixels.
  uint8_t height = 64;
  Controller controller = Controller::SSD1306;
  /// @brief 0x3C or 0x3D.  Some displays are labeled with 0x78 or 0x7A,
  /// which includes the read / write bit.
  uint8_t address = 0x3C;
  /// @brief Turns the picture by 180 degrees.
  bool upside_down = false;
};
```
<!-- end snippet -->

For instance:

<!-- snippet: doc/code/src/ssd1306_examples.cpp ssd1306_small ssd1306_sh1106 -->
```C++
typedef ssd1306::Display<Bus, {.height = 32}> Small;  // 0.91"
// ...
typedef ssd1306::Display<Bus, {.controller = ssd1306::Controller::SH1106}> Big;  // 1.3"
```
<!-- end snippet -->

If the picture is shifted by 2 pixels, and there are random pixels at the border, you
have selected the wrong controller.


## Text

The display is divided into 21 columns and 8 rows (4 rows with a height of 32).

* `move_to(column, row)`:  The first position is 0, 0.
* `print(...)` accepts the same arguments as [`Uart::print`](README_UART.md#sending).
  `\n` moves to the start of the next row.
* `print_big(...)` is the same with characters, which are twice as big.  They need the
  space of 2 x 2 normal ones, and `\n` moves down two rows.
* `clear()` removes everything, `clear_rest()` only the rest of the row.

Everything which doesn't fit is ignored.  There is no scrolling, and no automatic line
break.

New text replaces the old one.  Use `clear_rest()` if it might be shorter:

<!-- snippet: doc/code/src/ssd1306_examples.cpp ssd1306_rest -->
```C++
void show(uint16_t value) {
  Oled::move_to(0, 0);
  Oled::print("Value: ", value);
  Oled::clear_rest();  // The previous number might have been longer.
}
```
<!-- end snippet -->

Besides ASCII there are `° µ ä ö ü Ä Ö Ü ß`.  Use them in strings (`"°"`), not as single
characters (`'°'`).  Everything else is shown as `?`.


## Images

You can draw them in your source code.  Spaces and `.` are dark, all other characters are
bright:

<!-- snippet: doc/code/src/ssd1306_examples.cpp ssd1306_draw -->
```C++
constexpr auto heart PROGMEM = ssd1306::image(
  " ## ## ",
  "#######",
  "#######",
  " ##### ",
  "  ###  ",
  "   #   ");

void show_heart() {
  Oled::draw(60, 4, heart);  // x in pixels, row
}
```
<!-- end snippet -->

Don't forget `PROGMEM`: `draw` always reads the flash, and shows random pixels without it.

The compiler converts the text.  The avr only needs 7 bytes of flash for this heart.

`x` is any pixel, but vertically an image always starts at a row (every 8 pixels).


## Other functions

* `turn_off()` saves power.  The content is still there after `turn_on()`.
* `set_contrast(0 - 255)`
* `set_inverted(true)`:  dark text on a bright display.
* `command(...)` sends any command of the datasheet.

Only `init()` tells you if the display answers.  All other functions ignore errors.


## Rules

* Oleds lose their brightness.  Don't show the same picture for months.
* With 100 kHz `clear()` takes 0.1 s.  All displays support 400 kHz, which needs an avr
  with at least 6.4 MHz.
* The display needs a few ms after power on.  If `init()` returns an error, try it again.


## What was tested?

The driver is tested with simulated displays (SSD1306 with 64 and 32 rows, SH1106), which
check all commands.  Nothing has been tested with a real display yet.
