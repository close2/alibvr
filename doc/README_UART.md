# Uart (serial interface)

```C++
+++UART_EX+++
```

The uart is a class with only static functions: `Uart<Config{...}>`.  Pin 0
(`PIN_RXD`) is the input, pin 1 (`PIN_TXD`) the output.

`uart.h` doesn't start the system clock, and doesn't need it.


## Settings

Only list those you want to change, in this order:

```C++
+++UART_CONFIG+++
```

The compiler calculates the registers for the baud rate.  If the difference is
more than 2.5% you get an error.  At 8 MHz 38400 is a good choice, 57600 has an
error of 2.1%, and 115200 is impossible (3.5%).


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

```C++
+++UART_PRINT+++
```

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

```C++
+++UART_TASK+++
```

Bytes with a wrong parity bit or without a stop bit are ignored.  `error_task`
tells you about it, and about bytes which were lost because your program was
too slow.


## RS485

Transceivers for RS485 either send or receive.  `tx_active_task` is executed with
`true` before the first byte, and with `false` after the last stop bit.  Between
bytes the transmitter stays on:

```C++
+++UART_RS485+++
```

For Modbus there is [modbus.h](README_MODBUS.md).


## Without a copy

If the bytes are already in an array, or can be calculated, a `tx_buffer` is a waste
of RAM.  Use `tx_source` instead: this function returns the next byte, or nothing at
the end.  It is executed in the irq handler after you have called
`start_sending()`:

```C++
+++UART_SOURCE+++
```


## Together with tasks

The uart continues to work while the avr is [sleeping](README_TASKS.md#sleeping).
Every received byte wakes the avr, and all void tasks are executed: this is the
right place for `read()`.

This task sends a line every second:

```C++
+++UART_SLEEP+++
```


## Rules

* `write()` and `print()` must not be used in an irq handler, if your program
  uses them as well.  The same is true for `read()`.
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
