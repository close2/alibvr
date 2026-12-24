# Status

All subsystems are finished, and tested in a simulator
([simavr](https://github.com/buserror/simavr)).  Nothing has been tested on a real avr
since the library was converted to C++20.  The READMEs of the drivers list what was
tested.

The API might still change.


# Requirements:

* avr-gcc 14 or newer (with C++20) and avr-libc
* The headers of [avr-libstdcpp](https://github.com/modm-io/avr-libstdcpp),
  which are a git submodule:  `git submodule update --init`

```sh
avr-gcc -std=c++20 -Os -mmcu=atmega328p -fno-exceptions -fno-rtti \
  -fno-threadsafe-statics -fwhole-program \
  -I alibvr/src -I alibvr/third_party/avr-libstdcpp/include main.cpp
```

There is a `Makefile` in [project_template/src](project_template/src).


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

[Ports](README_PORTS.md)

[Analog to digital conversion](README_ADC.md)

[System clock](README_CLOCK.md)

[Tasks](README_TASKS.md)

[Timers and pwm](README_TIMERS.md)

[Uart (serial interface)](README_UART.md)

[SPI](README_SPI.md)

[TWI / I2C](README_TWI.md)

[Buttons and keypads](README_BUTTONS.md)

[Pin irqs](README_PIN_IRQS.md)

[LCD](README_LCD.md)

[Servos](README_SERVO.md)

[Modbus](README_MODBUS.md)

[Pulse uart (433 MHz)](README_PULSE_UART.md)

[Eeprom](README_EEPROM.md)

[Watchdog and power down](README_WATCHDOG.md)


# How does it work?

The library uses many features of C++14, C++17 and C++20.
[Modern C++ in alibvr](cpp/README.md) explains them, with examples from this
library.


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
| adc task `void f(const uint16_t&)` | `void f(uint16_t)` (the old one still works) |
| `set_8_byte`, `set_4_nibble` | `set_pins<IOReg::PORTx, ...>(value)`, the last pin is bit 0 |
| `get_8_byte` | `get_pins<IOReg::PINx, ...>()` |
| `set_8_bits`, `get_8_bits` | `set_bits<IOReg::PORTx, Bit<PIN_B1, 0>, ...>(value)`, `get_bits` |
| versions with `rB`, `rC` and `rD` | removed |
| `FastPwm1<...>`, `Ctc1<...>`,... | `alibvr::timers::Timer<1, Config{...}>` |
| `Uart<9600, ...>` | `alibvr::uart::Uart<Config{.baud = 9600, ...}>` |
| `Buffer`, `_buffer::Marker` | `alibvr::Buffer`, `alibvr::buffer::Marker` |
| `src/modbus.h`, `lcd.h`, `servo.h`,... | rewritten, see the READMEs |
| `buffer.pop(uint8_t& marked)` | `buffer.pop(bool& marked)` |

`PIN_B1::PIN` is now 0 or 1.  It used to be 0 or the bit in the register (2 in
this case).


# Tests

`test/run_tests.py` compiles all examples and runs the tests in a simulator.
It needs avr-gcc, avr-libc, gcc, libsimavr (Debian: `libsimavr-dev`) and python 3.

`tools/build_docs.py` copies the code snippets into this documentation.  Don't
edit this file, but the one in the directory `doc`.

# Examples:

The following code snippets are extracted from `example*.cpp` files in
[doc/code/src](doc/code/src).

## [Turn on an led](doc/code/src/example_led.cpp)
```C++
+++LED_EX+++
```

## [Turn on an led if analog input is below a treshhold](doc/code/src/example_adc.cpp)
```C++
+++ADC_EX+++
```

## [Use the system clock to measure your reaction speed](doc/code/src/example_clock_reaction.cpp)
```C++
+++CLOCK_REACT+++
```

## [React to a button](doc/code/src/example_button.cpp)
```C++
+++BUTTON_EX+++
```

## [Count pulses in an irq handler](doc/code/src/example_pin_irq.cpp)
```C++
+++PIN_IRQ_EX+++
```

## [Periodically toggle outputs](doc/code/src/example_tasks.cpp)
```C++
+++TASK_EX+++
```

## [Sleep if there is nothing to do](doc/code/src/example_sleep.cpp)
```C++
+++SLEEP_EX+++
```

## [Change the brightness of an led](doc/code/src/example_pwm.cpp)
```C++
+++TIMER_EX_PWM+++
```

## [Send and receive text](doc/code/src/example_uart.cpp)
```C++
+++UART_EX+++
```

## [Read a temperature sensor](doc/code/src/example_twi.cpp)
```C++
+++TWI_EX+++
```

## [Use an external analog to digital converter](doc/code/src/example_spi.cpp)
```C++
+++SPI_EX+++
```

## [Show text on a display](doc/code/src/example_lcd.cpp)
```C++
+++LCD_EX+++
```

## [Move servos](doc/code/src/example_servo.cpp)
```C++
+++SERVO_EX+++
```

## [Let a modbus master control the avr](doc/code/src/example_modbus.cpp)
```C++
+++MODBUS_EX+++
```

## [Remember settings](doc/code/src/example_eeprom.cpp)
```C++
+++EEPROM_EX+++
```

## [Use a battery for years](doc/code/src/example_power.cpp)
```C++
+++POWER_EX+++
```
