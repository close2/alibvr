# Pulse uart

Sends bytes with cheap 433 MHz modules:

<!-- snippet: doc/code/src/example_pulse_uart.cpp pulse_uart_ex -->
```C++
using namespace alibvr;

typedef PIN_C1 Led;

typedef pulse_uart::Tx<PIN_D4, {.zero_us = 1000}> Transmitter;
typedef pulse_uart::Rx<PIN_D3, {.zero_us = 1000, .rx_buffer = 8}> Receiver;
ALIBVR_PULSE_UART(Receiver);

int main() {
  Led::DDR = ports::DataDirection::Output;
  Transmitter::init();
  Receiver::init();
  for (;;) {
    Transmitter::write('x');
    if (const auto c = Receiver::read()) {
      if (*c == 'x') Led::toggle();
    }
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

A normal uart doesn't work with those modules.  They only transmit _changes_, and
distort the length of pulses.  This protocol only uses the time between two rising
edges:

```
 ▔▔▁▁▁▁▁▔▁▔▁▁▔▁▔
   |sync |0|1 |0|
```

| Symbol | Time |
| ------ | ---- |
| 0 | `zero_us` |
| 1 | 1.5 * `zero_us` |
| start of a byte | 3 * `zero_us` |

A byte needs up to 15 * `zero_us`.  With 1000 µs this is about 70 bytes per second.

The idea is from [Roman Black](http://www.romanblack.com/RF/cheapRFmodules.htm).


## Settings

The transmitter:

<!-- snippet: src/pulse_uart.h pulse_uart_tx_config -->
```C++
struct TxConfig {
  /// @brief The duration of a 0.  Must be the same for both sides.
  uint16_t zero_us = 1000;
  /// @brief The output is low while nothing is sent.
  bool inverted = false;
};
```
<!-- end snippet -->

It waits until everything has been sent.  `write(byte)` sends one byte, `print(...)`
accepts the same arguments as [`Uart::print`](README_UART.md#sending).

The receiver uses a [pin change irq](README_PIN_IRQS.md#change), and must be registered
with `ALIBVR_PULSE_UART`:

<!-- snippet: src/pulse_uart.h pulse_uart_rx_config -->
```C++
struct RxConfig {
  uint16_t zero_us = 1000;
  bool inverted = false;

  /// @brief The number of received bytes which can wait for read() (0 - 255).
  uint8_t rx_buffer = 0;
  /// @brief Executed in the irq handler for every received byte.
  void (*rx_task)(uint8_t) = nullptr;
};
```
<!-- end snippet -->


## Rules

* Without a signal, the receiver module amplifies noise.  Sometimes it looks like valid
  bytes.  Always send an address and a checksum.
* Most modules need some time to adjust to the signal.  Send a few additional bytes
  first.
* `write()` and `print()` never return if irqs are disabled, because then the clock doesn't
  run.  Don't use them in irq handlers.
* Time is measured with the [system clock](README_CLOCK.md).  At 1 MHz `zero_us` must be
  at least 512, at 8 MHz 64.


## What was tested?

Transmitter and receiver are tested together in the simulator, with a cable and not with
a radio.  Nothing has been tested on a real avr yet.
