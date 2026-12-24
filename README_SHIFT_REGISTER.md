# Shift registers

More outputs with 74HC595 chips.  8 for every chip:

<!-- snippet: doc/code/src/example_shift_register.cpp shift_register_ex -->
```C++
using namespace alibvr;

// 16 outputs
typedef shift_register::Outputs<{.latch = PIN_B1(), .count = 2}> Outputs;
typedef Outputs::Pin<0> Led;     // QA of the first chip
typedef Outputs::Pin<15> Relay;  // QH of the second chip

int main() {
  Outputs::init();
  Relay::PORT = 1;
  for (;;) {
    Led::toggle();
    _delay_ms(500);
  }
}
```
<!-- end snippet -->


## Connection

| 74HC595 | Other names | Connected with |
| ------- | ----------- | -------------- |
| SRCLK (11) | SH_CP | `PIN_SCK` (13, B5), all chips |
| RCLK (12) | ST_CP | any pin (`.latch`), all chips |
| SER (14) | DS | `PIN_MOSI` (11, B3).  Every other chip: QH' (9) of the previous one |
| OE (13) | G | GND, or any pin (`.output_enable`), all chips |
| SRCLR (10) | MR | 5 V |
| QA - QH (15, 1 - 7) | Q0 - Q7 | your leds, relays,... |

A chip can deliver up to 70 mA for all outputs together.  With 8 leds this is less than 9 mA
for every one.

The pins of the [hardware spi](README_SPI.md) are used.  `PIN_MISO` isn't needed, but it
can only be used for something else as an input.  `PIN_SS` (10, B2) becomes an output, and is
a good choice for `.latch`.


## Settings

<!-- snippet: src/shift_register.h shift_register_config -->
```C++
struct Config {
  AnyPin latch;  // RCLK, ST_CP
  /// @brief The number of chips.
  uint8_t count = 1;
  /// @brief OE, G.  Without it, the outputs have random values until init().
  AnyPin output_enable = {};

  /// @brief The values of the outputs of every chip after init().  Bit 0 is QA.
  uint8_t initial = 0;
  /// @brief In Hz.  See spi::Config.
  uint32_t max_frequency = 4000000;
};
```
<!-- end snippet -->

When the power is turned on, the outputs of the chips have random values.  If this is a
problem (motors, relays), connect OE with a pin of the avr, and with 5 V through a 10 kOhm
resistor.  Then all outputs are disconnected until `init()` has set the correct values.
`turn_off()` and `turn_on()` do the same at any time.


## Changing outputs

The outputs are numbered.  0 - 7 are QA - QH of the first chip, 8 - 15 those of the second
one.  `Outputs::Pin<number>` is similar to a pin of the avr:

* `Pin::PORT = value`
* `bool value = Pin::PORT` is the last value
* `Pin::toggle()`

If the number is only known when your program runs, use `set(number, value)` and
`get(number)`.

Every change sends the values of all outputs, which only takes a few µs for every
chip.  `hold()` returns an object.  Nothing is sent as long as it exists:

<!-- snippet: doc/code/src/shift_register_examples.cpp shift_register_hold -->
```C++
void traffic_light(bool go) {
  typedef Outputs::Pin<8> Red;
  typedef Outputs::Pin<10> Green;
  const auto hold = Outputs::hold();
  Red::PORT = !go;
  Green::PORT = go;
}  // Now both change at the same time.
```
<!-- end snippet -->

`write<chip>(byte)` sets the 8 outputs of one chip, and `write(array)` all of them:

<!-- snippet: doc/code/src/shift_register_examples.cpp shift_register_all -->
```C++
void show_level(uint8_t level) {
  for (uint8_t i = 0; i < 8; i++) Outputs::set(i, i < level);  // sent 8 times
}

void show_level_fast(uint8_t level) {
  Outputs::write<0>((1 << level) - 1);  // all outputs of the first chip
}

void all_off() {
  const uint8_t off[2] = {};
  Outputs::write(off);
}
```
<!-- end snippet -->


## Rules

* `Outputs::Pin` isn't a real pin: it has no `DDR` and no `PIN`, and can't be used with
  other drivers (`Lcd`, `Servos`, `spi::Device`,...).  Compiling fails if you try it.
* Don't change outputs in irq handlers.  They might interrupt another spi transfer.
* Pwm isn't possible.  To dim all outputs together, connect OE with the output of a
  [timer](README_TIMERS.md#pwm) instead of using `.output_enable`.
* Other devices can share the spi pins.  Initialize them first, because `init()` already
  sends something.  What is sent to them also moves through the shift registers, but the
  outputs don't change.


## What was tested?

The simulator contains a row of 3 chips, which checks the spi settings and the latch.
Another spi device was used at the same time.  Nothing has been tested with real chips
yet.
