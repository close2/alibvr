# Uart (serial interface)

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

The uart is a class with only static functions: `Uart<{...}>`.  Pin 0
(`PIN_RXD`) is the input, pin 1 (`PIN_TXD`) the output.

`uart.h` doesn't start the system clock, and doesn't need it.


## Settings

Only list those you want to change, in this order:

<!-- snippet: src/uart.h uart_config -->
```C++
struct Config {
  uint32_t baud = 9600;

  /// @brief The number of bytes which can wait until they are sent (0 - 255).
  uint8_t tx_buffer = 0;
  /// @brief The number of received bytes which can wait for read() (0 - 255).
  uint8_t rx_buffer = 0;

  uint8_t data_bits = 8;  // 5 - 8
  Parity parity = Parity::None;
  uint8_t stop_bits = 1;  // 1 - 2

  /// @brief Executed in the irq handler for every received byte.
  void (*rx_task)(uint8_t) = nullptr;
  /// @brief Executed for every error.  Without buffer or rx_task it is
  /// called by read().
  void (*error_task)(Error) = nullptr;

  /// @brief Instead of a tx_buffer: returns the next byte, or nothing if
  /// there isn't one.  Executed in the irq handler after start_sending().
  std::optional<uint8_t> (*tx_source)() = nullptr;
  /// @brief Executed with true before the first byte, and with false after the
  /// last stop bit.  Needs a tx_buffer or tx_source.  Made for RS485
  /// transceivers, which can't send and receive at the same time.
  void (*tx_active_task)(bool) = nullptr;

  /// @brief Compiling fails if the baud rate isn't possible with this
  /// precision (in 1/1000).
  ///
  /// Both sides together may only differ by 3 - 4%.  The datasheet recommends that each side
  /// is better than 1.5 - 2%.  The default is higher, because it is common to use 115200 with
  /// 16 MHz (2.1%).  This works if the other side is precise.
  uint16_t max_baud_error = 25;
};
```
<!-- end snippet -->

The compiler calculates the registers for the baud rate.  If the difference is
more than 2.5% you get an error.  At 8 MHz 38400 is a good choice, 57600 has an
error of 2.1%, and 115200 is impossible (3.5%).

The datasheet recommends at most 2% (1.5% with a parity bit), and this includes the error of the
other side and of your oscillator.  With the internal oscillator, which isn't precise, choose
a baud rate with a small error, for instance `.max_baud_error = 5` (0.5%).


## With or without buffers

**Without buffers** no irqs are needed, and you don't have to register anything.
`write()` waits until the previous byte has been sent, and you have to call
`read()` often enough.  The hardware can only store two bytes.

**With buffers** the bytes are sent and received by irq handlers, while your
program does something else.  The uart must be registered with `ALIBVR_UART`, and
the interrupt handlers have to be generated after your main (`ALIBVR_IRQS();`).
If you forget it, linking fails.

`tx_buffer` and `rx_buffer` are independent.


## Sending

`write(byte)` sends one byte.  `print(...)` sends text:

<!-- snippet: doc/code/src/uart_examples.cpp uart_print -->
```C++
Serial::print("Voltage: "_flash, mv, " mV, 0x"_flash, text::Hex(mv), '\n');
```
<!-- end snippet -->

Possible arguments are characters, strings, all integers, and `text::Hex(number)`.
A `uint8_t` is printed as number.

Strings with `_flash` don't need any RAM.  All others are copied to the RAM when
the avr starts, and stay there.

If the buffer is full `print` and `write` wait.  `can_write()` tells you if there
is still space for a byte.  `flush()` waits until really everything has been
sent.


## Receiving

`read()` returns a `std::optional<uint8_t>`: either a byte or nothing.  It never
waits.  `wait_and_read()` does.

Or let the irq handler execute your function for every byte:

<!-- snippet: doc/code/src/uart_examples.cpp uart_task -->
```C++
// Turns an led on or off, as soon as '1' or '0' is received.
void on_byte(uint8_t c) {
  if (c == '1') PIN_C1::PORT = 1;
  if (c == '0') PIN_C1::PORT = 0;
}

volatile uint8_t errors = 0;

typedef uart::Uart<{
  .baud = 38400,
  .tx_buffer = 40,
  .parity = uart::Parity::Even,
  .rx_task = on_byte,
  .error_task = [](uart::Error) { errors = errors + 1; }
}> Serial;
ALIBVR_UART(Serial);
```
<!-- end snippet -->

Bytes with a wrong parity bit or without a stop bit are ignored.  `error_task`
tells you about it, and about bytes which were lost because your program was
too slow.


## RS485

Transceivers for RS485 either send or receive.  `tx_active_task` is executed with
`true` before the first byte, and with `false` after the last stop bit.  Between
bytes the transmitter stays on:

<!-- snippet: doc/code/src/uart_examples.cpp uart_rs485 -->
```C++
typedef uart::Uart<{
  .tx_buffer = 32,
  .tx_active_task = [](bool on) { PIN_D2::PORT = on; }  // DE and /RE
}> Rs485;
```
<!-- end snippet -->

For Modbus there is [modbus.h](README_MODBUS.md).


## Without a copy

If the bytes are already in an array, or can be calculated, a `tx_buffer` is a waste
of RAM.  Use `tx_source` instead: this function returns the next byte, or nothing at
the end.  It is executed in the irq handler after you have called
`start_sending()`:

<!-- snippet: doc/code/src/uart_examples.cpp uart_source -->
```C++
uint8_t frame[100];
uint8_t position = sizeof(frame);

typedef uart::Uart<{
  .tx_source = []() -> std::optional<uint8_t> {
    if (position == sizeof(frame)) return {};
    return frame[position++];
  }
}> Sender;

void send_frame() {
  position = 0;
  Sender::start_sending();
}
```
<!-- end snippet -->


## Together with tasks

The uart continues to work while the avr is [sleeping](README_TASKS.md#sleeping).
Every received byte wakes the avr, and all void tasks are executed: this is the
right place for `read()`.

This task sends a line every second:

<!-- snippet: doc/code/src/uart_examples.cpp uart_sleep -->
```C++
// The avr sleeps while the bytes are sent.
ALIBVR_SLEEP_IF_IDLE();

uint32_t report(uint32_t) {
  Serial::print("adc: "_flash, Adc::adc_10bit(), " errors: 0x"_flash, text::Hex(uint8_t(errors)), '\n');
  return clock::ms_to_units<1000>();
}
ALIBVR_TASK(report);
```
<!-- end snippet -->


## Rules

* `write()` and `print()` must not be used in an irq handler, if your program
  uses them as well.  The same is true for `read()`.
* After `turn_off()` the pin `PIN_TXD` has a pull up, so that the other side doesn't receive
  noise.
* Call `flush()` or `turn_off()` before you use a sleep mode deeper than idle.


## Size

At 8 MHz, avr-gcc 14.2 with `-Os`:

| Program | Flash | RAM |
| ------- | ----: | --: |
| `write()` without buffers | 200 | 0 |
| `print("Hello"_flash)` | 216 | 0 |
| `print("Hello")` | 236 | 6 |
| `print("Hello "_flash, number)` | 368 | 0 |
| the same with `printf_P` | 1800 | 20 |
| the example at the top | 816 | 86 |


## What was tested?

Sending, receiving, buffers and `flush()` are tested in the simulator.  Frame,
parity and overrun errors aren't, because the simulator doesn't create them.
Nothing has been tested on a real avr yet.
