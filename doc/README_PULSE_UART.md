# Pulse uart

Sends bytes with cheap 433 MHz modules:

```C++
+++PULSE_UART_EX+++
```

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

```C++
+++PULSE_UART_TX_CONFIG+++
```

It waits until everything has been sent.  `write(byte)` sends one byte, `print(...)`
accepts the same arguments as [`Uart::print`](README_UART.md#sending).

The receiver uses a [pin change irq](README_PIN_IRQS.md#change), and must be registered
with `ALIBVR_PULSE_UART`:

```C++
+++PULSE_UART_RX_CONFIG+++
```


## Rules

* Without a signal, the receiver module amplifies noise.  Sometimes it looks like valid
  bytes.  Always send an address and a checksum.
* Most modules need some time to adjust to the signal.  Send a few additional bytes
  first.
* Time is measured with the [system clock](README_CLOCK.md).  At 1 MHz `zero_us` must be
  at least 512, at 8 MHz 64.


## What was tested?

Transmitter and receiver are tested together in the simulator, with a cable and not with
a radio.  Nothing has been tested on a real avr yet.
