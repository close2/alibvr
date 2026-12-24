# Status

All subsystems are finished, and tested in a simulator
([simavr](https://github.com/buserror/simavr)), with 1, 8, 16 and 20 MHz.  Nothing has been
tested on a real avr since the library was converted to C++20.  Every README lists what was
tested.

The API might still change.


# Requirements:

* avr-gcc 14 or newer (with C++20) and avr-libc
* The headers of [avr-libstdcpp](https://github.com/modm-io/avr-libstdcpp),
  which are a git submodule:  `git submodule update --init`

```sh
avr-gcc -std=c++20 -Os -mmcu=atmega328p -DF_CPU=16000000UL \
  -fno-exceptions -fno-rtti -fno-threadsafe-statics -fwhole-program \
  -I alibvr/src -I alibvr/third_party/avr-libstdcpp/include main.cpp
```

* **`F_CPU` is the frequency of your avr in Hz**, and must always be defined.  All times and baud
  rates depend on it: 16000000 for an arduino, 8000000 for the internal oscillator.  A new chip
  runs with 1000000, until you change its fuses.
* `-fwhole-program` is only possible for programs with a single `.cpp` file.  With several files
  use `-flto` instead.

[project_template](project_template) is a small program with a `Makefile`, which does all of
this.  Copy it to start your own one.


# Goal of this library:

This is library for the *atmega 328*.  This is the IC used in arduinos.

Instead of defining pins and settings with C-macros, everything is set
using C/C++ code.  This is mostly possible through template arguments.

For instance pin definitions are passed around as template arguments.

This class _never_ creates objects!  Everything is static and resolved
during compile time, making the generated code very compact and
efficient.  *This is not a typical C++ library!*

Only very few features are implemented using C-macros: registering tasks
and irq handlers.

This library is only tested with `gcc`!


# Documentation:

This README shows some simple examples.  Only parts of the
functionality of `alibvr` are covered.

Every subsystem has its own README_*.  I've tried to show the complete
functionality in those READMEs.

If you still need more detailed information use the
[doxygen](http://close2.github.io/alibvr/doxygen/html/) documentation
or simply read the comments in the code itself.

I find doxygen documentations hard to read and hope that most use cases
are covered through examples in the READMEs, but the doxygen comments
are _far_ more detailed.


# Subsystems:

The parts of the avr:

* [Ports](README_PORTS.md)
* [Pin irqs](README_PIN_IRQS.md)
* [System clock](README_CLOCK.md)
* [Tasks](README_TASKS.md)
* [Timers and pwm](README_TIMERS.md)
* [Input capture](README_INPUT_CAPTURE.md): measures frequencies and pulses
* [Analog to digital conversion](README_ADC.md)
* [Analog comparator](README_ANALOG_COMPARATOR.md)
* [Uart (serial interface)](README_UART.md)
* [SPI](README_SPI.md)
* [TWI / I2C](README_TWI.md)
* [Eeprom](README_EEPROM.md)
* [Watchdog and power down](README_WATCHDOG.md)

Input:

* [Buttons and keypads](README_BUTTONS.md)
* [Rotary encoders](README_ENCODER.md)
* [Infrared remote controls (NEC)](README_INFRARED.md), also as sender

Sensors:

* [DS18B20 (temperature) and 1-Wire](README_DS18B20.md)
* [DHT22, DHT11 (temperature and humidity)](README_DHT.md)
* [BME280 (temperature, pressure and humidity)](README_BME280.md)
* [HC-SR04 (distance)](README_SONAR.md)

Displays and leds:

* [LCD](README_LCD.md)
* [SSD1306 (oled)](README_SSD1306.md)
* [MAX7219 (7-segment digits and led matrices)](README_MAX7219.md)
* [WS2812 (RGB leds, NeoPixel)](README_WS2812.md)

Motors:

* [Servos](README_SERVO.md)
* [Stepper motors](README_STEPPER.md)

Radio and bus:

* [nRF24L01+ (2.4 GHz)](README_NRF24.md)
* [Pulse uart (433 MHz)](README_PULSE_UART.md)
* [Modbus](README_MODBUS.md)

Other chips:

* [74HC595 (more outputs)](README_SHIFT_REGISTER.md)
* [DS3231 (clock with battery)](README_DS3231.md)
* [Recipes for I2C chips](README_I2C_RECIPES.md): PCF8574, MCP23017, LM75, 24C02, BH1750,
  ADS1115, MCP4725, INA219, MPU6050


# How does it work?

The library uses many features of C++14, C++17 and C++20.
[Modern C++ in alibvr](cpp/README.md) explains them, with examples from this
library.


## Settings

The settings of a class are written in braces, by name:

```C++
typedef alibvr::uart::Uart<{.baud = 9600, .tx_buffer = 32}> Serial;
```

* Everything you don't write has a default value.
* The order must be the same as in the struct `Config` in the header file.
* Pins need parentheses: `.input = PIN_ADC3()`.
* If the error message only says `could not convert '{...}'`, write the name of the struct:
  `Uart<alibvr::uart::Config{.baud = 9600}>`.  gcc then tells you which name or value is
  wrong.


## Conventions

Most classes only have static functions with the same names:

* `init()` must be called first.  It configures the pins and enables the irqs of this class.
  Displays and sensors on the I2C bus return a `Result`.
* `turn_off()` is the opposite, wherever there is something to turn off.  Exceptions: a
  `Timer` has `start()` and `stop()`, pin irqs `enable()` and `disable()`.
* `start()` starts one measurement and doesn't wait for it.
* Functions which might fail return a `Result`, which must be used, or a `std::optional`.
* Classes which need irqs have a macro `ALIBVR_...` to register them.  Linking fails if you
  forget it.
* **Global irqs are turned on** by `init()` of everything which needs irqs, and even before
  `main` by the [system clock](README_CLOCK.md).  If you want to do this yourself, compile _all_
  files with `-DALIBVR_NO_GLOBAL_IRQ`, and call `sei()`.
* Your functions (`task`, `on_...`) are executed in an irq handler, and must be short.  The
  exceptions are buttons and modbus, which use `ALIBVR_EXEC_TASKS`.
* Buses and sensors turn on the pull up resistors of the avr if they are strong enough:
  `internal_pull_up` is `true` for I2C, the DHT22 and encoders, but not for 1-Wire.
* Writing a single pin (`PIN_B1::PORT = 1`) is always possible, even if an irq handler uses
  other pins of the same port.


# Converting old programs

This library used C++11 until 2026.  Those are the differences:

| Old | New |
| --- | --- |
| `-std=c++11` | `-std=c++20`, and the include path of avr-libstdcpp |
| `ports::`, `clock::`, `adc::`,... | `alibvr::ports::`, `alibvr::clock::`,... |
| `ALIBVR_NAMESPACE_*` | removed |
| `#define NEW_TASK f`<br>`#include REGISTER_TASK` | `ALIBVR_TASK(f);` |
| `EXEC_TASKS();` | `ALIBVR_EXEC_TASKS();`  It doesn't return anything. |
| `#define NEW_IRQ_TASK f`<br>`#include REGISTER_IRQ_INT0` | `ALIBVR_IRQ_TASK(INT0, f);` |
| `#define NEW_ADC MyAdc`<br>`#include REGISTER_ADC` | `ALIBVR_ADC(MyAdc);` |
| `#include REGISTER_IRQS` | `ALIBVR_IRQS();` |
| adc task `void f(const uint16_t&)` | `void f(uint16_t)` |
| `set_8_byte`, `set_4_nibble` | `set_pins<IOReg::PORTx, ...>(value)`, the last pin is bit 0 |
| `get_8_byte` | `get_pins<IOReg::PINx, ...>()` |
| `set_8_bits`, `get_8_bits` | `set_bits<IOReg::PORTx, Bit<PIN_B1, 0>, ...>(value)`, `get_bits` |
| versions with `rB`, `rC` and `rD` | removed |
| `FastPwm1<...>`, `Ctc1<...>`,... | `alibvr::timers::Timer<1, {...}>` |
| `Uart<9600, ...>` | `alibvr::uart::Uart<{.baud = 9600, ...}>` |
| `Adc<Ref::V1_1, PIN_ADC5, Mode::FreeRunning, f>` | `Adc<{.ref = Ref::V1_1, .input = PIN_ADC5(), .mode = Mode::FreeRunning, .task = f}>` |
| `Input::Unset` | don't set `.input` |
| `init<PIN_ADC3, Ref::V1_1>()` | `init<PIN_ADC3>()` or `init<{.ref = Ref::V1_1, .input = PIN_ADC3()}>()` |
| `adc_8bit<true>()` | `adc_8bit<Wait::Sleep>()` |
| `Buffer<16, _buffer::Marker::WithMarkers, true>` | `alibvr::Buffer<16, {.markers = true, .overwrite_if_full = true}>` |
| `src/modbus.h`, `lcd.h`, `servo.h`,... | rewritten, see the READMEs |
| `buffer.pop(uint8_t& marked)` | `buffer.pop(bool& marked)` |

`PIN_B1::PIN` is now 0 or 1.  It used to be 0 or the bit in the register (2 in
this case).


# Tests

`test/run_tests.py` compiles all examples, and runs them and the tests in a simulator.
It needs avr-gcc, avr-libc, gcc, make, libsimavr (Debian: `libsimavr-dev`) and python 3.

The code in this documentation is copied from files which are compiled by the
tests.  The start and the end of a snippet are marked with the same line, for
instance `// [uart_ex]`.  In the documentation the snippet is inserted between
two comments:

    <!-- snippet: doc/code/src/example_uart.cpp uart_ex -->
    <!-- end snippet -->

Run `tools/build_docs.py` after changing the code of a snippet.

# Examples:

The following code snippets are extracted from `example*.cpp` files in
[doc/code/src](doc/code/src).

## [Turn on an led](doc/code/src/example_led.cpp)
<!-- snippet: doc/code/src/example_led.cpp led_ex -->
```C++
typedef PIN_C2 Led;

Led::DDR = alibvr::ports::DataDirection::Output;   // Put Led pin into output mode.
Led::PORT = 1;  // Set Led pin output to high. (I.e. turn it on.)
```
<!-- end snippet -->

## [Turn on an led if analog input is below a treshhold](doc/code/src/example_adc.cpp)
<!-- snippet: doc/code/src/example_adc.cpp adc_ex -->
```C++
typedef PIN_C2 Led;
typedef PIN_ADC0 AnalogIn;

// Only one byte is pushed onto the stack because of the uint8_t cast.
void f(uint16_t result) {
  Led::PORT = ((uint8_t)result) > 0x0F;
}

typedef alibvr::adc::Adc<{
  .ref = alibvr::adc::Ref::V1_1,
  .input = AnalogIn(),
  .mode = alibvr::adc::Mode::FreeRunning,
  .task = f
}> MyAdc;
ALIBVR_ADC(MyAdc);

int main(void) {
  Led::DDR = alibvr::ports::DataDirection::Output;   // Put Led pin into output mode.
  Led::PORT = 1;  // Set Led pin output to high. (I.e. turn it on.)

  MyAdc::init();
  MyAdc::start_adc_8bit();
```
<!-- end snippet -->

## [Use the system clock to measure your reaction speed](doc/code/src/example_clock_reaction.cpp)
<!-- snippet: doc/code/src/example_clock_reaction.cpp clock_react -->
```C++
const uint32_t fastReaction = ms_to_units<100>();
const uint32_t startTimer = Clock;
Led::PORT = 1;
while (Button::PIN != 1);
const uint32_t stopTimer = Clock;
if ((stopTimer - startTimer) < fastReaction) {
  FastLed::PORT = 1;
}
```
<!-- end snippet -->

## [React to a button](doc/code/src/example_button.cpp)
<!-- snippet: doc/code/src/example_button.cpp button_ex -->
```C++
using namespace alibvr;
using namespace alibvr::buttons;

typedef PIN_DIP_28 Led;

// The button connects the pin with GND.
typedef Button<PIN_DIP_4, {
  .on_click = [] { Led::toggle(); },
  .on_long_press = [] { Led::PORT = 0; }
}> OnOff;
ALIBVR_BUTTONS(OnOff);

int main() {
  Led::DDR = ports::DataDirection::Output;
  OnOff::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

## [Count pulses in an irq handler](doc/code/src/example_pin_irq.cpp)
<!-- snippet: doc/code/src/example_pin_irq.cpp pin_irq_ex -->
```C++
using namespace alibvr;
using namespace alibvr::pin_irqs;

volatile uint16_t pulses = 0;
void count() { pulses = pulses + 1; }

typedef External<PIN_INT0, Edge::Rising, count> Counter;
ALIBVR_PIN_IRQ(Counter);

int main() {
  PIN_INT0::setToInput(ports::PullUp::Off);
  Counter::enable();
  for (;;) {
    // ...
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

## [Periodically toggle outputs](doc/code/src/example_tasks.cpp)
<!-- snippet: doc/code/src/example_tasks.cpp task_ex -->
```C++
uint16_t toggleLed1(uint16_t) {
  Led1::toggle();
  return alibvr::clock::ms_to_units<200>();
}
ALIBVR_TASK(toggleLed1);

// Instead of fetching the current input from a pin,
// an irq-task could set a flag.  The current code
// would toggle continuously while the button is pressed.
void toggleLedButton(uint32_t) {
  if (Button::PIN) {
    LedButton::toggle();
  }
}
ALIBVR_TASK(toggleLedButton);

int main(void) {
  initPorts();
  for(;;) {
    ALIBVR_EXEC_TASKS();
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

## [Sleep if there is nothing to do](doc/code/src/example_sleep.cpp)
<!-- snippet: doc/code/src/example_sleep.cpp sleep_ex -->
```C++
ALIBVR_SLEEP_IF_IDLE();

uint32_t blink(uint32_t) {
  Led::toggle();
  return alibvr::clock::ms_to_units<1000>();
}
ALIBVR_TASK(blink);

// The irq handler wakes the avr, and only remembers what has to be done.
volatile bool button_pressed = false;
ALIBVR_IRQ_TASK(INT0, [] { button_pressed = true; });

// The second half of the irq handler.  void tasks are executed after every
// irq and don't prevent sleeping.
void on_button(uint8_t) {
  if (button_pressed) {
    button_pressed = false;
    LedButton::toggle();
  }
}
ALIBVR_TASK(on_button);
```
<!-- end snippet -->

## [Change the brightness of an led](doc/code/src/example_pwm.cpp)
<!-- snippet: doc/code/src/example_pwm.cpp timer_ex_pwm -->
```C++
using namespace alibvr::timers;

typedef Timer<2, {
  .mode = Mode::FastPwm,
  .prescale = ClockSelect::Clock64,
  .output_a = Output::NonInverting  // PIN_OC2A
}> Dimmer;

// Makes the led brighter and darker again.
uint16_t fade(uint16_t) {
  static uint8_t brightness = 0;
  static int8_t step = 1;
  brightness += step;
  if (brightness == 0 || brightness == Dimmer::top) step = -step;
  Dimmer::A::set(brightness);
  return alibvr::clock::ms_to_units<4>();
}
ALIBVR_TASK(fade);

int main() {
  Dimmer::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

## [Send and receive text](doc/code/src/example_uart.cpp)
<!-- snippet: doc/code/src/example_uart.cpp uart_ex -->
```C++
using namespace alibvr::uart;

typedef Uart<{.baud = 9600, .tx_buffer = 32, .rx_buffer = 16}> Serial;
ALIBVR_UART(Serial);

int main() {
  Serial::init();
  Serial::print("Type something!\r\n"_flash);
  for (;;) {
    if (const auto c = Serial::read()) {
      Serial::print("You have typed ", char(*c), ", which is ", *c, "\r\n");
    }
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

## [Read a temperature sensor](doc/code/src/example_twi.cpp)
<!-- snippet: doc/code/src/example_twi.cpp twi_ex -->
```C++
using namespace alibvr;

typedef twi::Master<> Bus;  // 100 kHz
typedef twi::Device<Bus, 0x48> Lm75;  // A temperature sensor
typedef uart::Uart<{}> Serial;

int main() {
  Bus::init();
  Serial::init();
  for (;;) {
    // Register 0 has two bytes.  The first one contains whole degrees.
    if (const auto temperature = Lm75::read_register<int16_t>(0)) {
      Serial::print(*temperature / 256, " C\r\n");
    } else {
      Serial::print("no sensor\r\n");
    }
  }
}
```
<!-- end snippet -->

## [Use an external analog to digital converter](doc/code/src/example_spi.cpp)
<!-- snippet: doc/code/src/example_spi.cpp spi_ex -->
```C++
using namespace alibvr;
using namespace alibvr::spi;

// An analog to digital converter with 12 bits (MCP3208)
typedef Device<PIN_C0, {.max_frequency = 1000000, .mode = 0}> Adc;

uint16_t read_adc(uint8_t channel) {
  const auto adc = Adc::select();
  adc.transfer(0b110 | channel >> 2);
  const uint8_t high = adc.transfer(channel << 6);
  const uint8_t low = adc.transfer();
  return (high & 0xF) << 8 | low;
}  // Not selected any more.

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Adc::init();
  for (;;) PIN_C1::PORT = read_adc(0) > 2047;
}
```
<!-- end snippet -->

## [Show text on a display](doc/code/src/example_lcd.cpp)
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

## [Move servos](doc/code/src/example_servo.cpp)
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

## [Let a modbus master control the avr](doc/code/src/example_modbus.cpp)
<!-- snippet: doc/code/src/example_modbus.cpp modbus_ex -->
```C++
using namespace alibvr;
using namespace alibvr::modbus;

uint16_t values[10];  // The master may read and write them.

typedef Slave<
  {.address = 7, .baud = 9600},
  Register<100, &values>,                                        // 100 - 109
  InputRegister<0, [] { return clock::now<uint16_t>(); }>,       // read only
  Coil<0, [] { return bool(PIN_C1::PORT); }, [](bool on) { PIN_C1::PORT = on; }>
> Modbus;
ALIBVR_MODBUS(Modbus);

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Modbus::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

## [Remember settings](doc/code/src/example_eeprom.cpp)
<!-- snippet: doc/code/src/example_eeprom.cpp eeprom_ex -->
```C++
using namespace alibvr;

struct Settings {
  uint8_t brightness = 100;
  uint16_t delay_ms = 500;
};
typedef eeprom::Variable<Settings> Stored;

int main() {
  Settings settings = Stored::load().value_or(Settings{});
  settings.brightness += 10;
  Stored::save(settings);
}
```
<!-- end snippet -->

## [Use a battery for years](doc/code/src/example_power.cpp)
<!-- snippet: doc/code/src/example_power.cpp power_ex -->
```C++
using namespace alibvr;

typedef PIN_C1 Led;

// Flashes every 4 seconds.  A battery lasts for years.
int main() {
  Led::DDR = ports::DataDirection::Output;
  for (;;) {
    Led::PORT = 1;
    power::power_down_for(watchdog::Timeout::Ms16);
    Led::PORT = 0;
    power::power_down_for(watchdog::Timeout::S4);
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->
