# SPI

```C++
+++SPI_EX+++
```

| Pin | Name | Connected with |
| --- | ---- | -------------- |
| 13 (B5) | `PIN_SCK` | the clock of all devices |
| 11 (B3) | `PIN_MOSI` | SDI, DI, SI,... of all devices |
| 12 (B4) | `PIN_MISO` | SDO, DO, SO,... of all devices |
| any | your choice | CS, SS, CE,... of one device |


## Settings

Every device has its own settings.  They are applied when it is selected:

```C++
+++SPI_CONFIG+++
```


## Transferring bytes

`select()` returns an object.  The device is selected until this object is
destroyed, which happens automatically at the end of the block or function.  It
is not possible to transfer anything without selecting a device first, or to
forget to deselect it.  ([How this works](cpp/types.md#objects-which-clean-up))

* `transfer(byte)` sends a byte and returns the byte which is received at the same
  time.
* `transfer()` sends 0xFF.
* `write(bytes)` sends an array (or everything else which can be converted to
  `std::span`).
* `read(bytes)` receives as many bytes as fit into the array.

```C++
+++SPI_BYTES+++
```

All those functions wait.  There is no version with irqs: at F_CPU / 2 a byte is
transferred in 16 cycles, but an irq handler needs more than 30.


## Rules

* Call `init()` of _all_ devices before you select the first one.
* Never select two devices at the same time.
* Pin 10 (`PIN_SS`, B2) always becomes an output, even if you don't use it.  As
  input it could switch the avr to slave mode.  You may use it as output for
  anything you want.


## The avr as slave

Another avr (or a Raspberry Pi) is the master.  Pin 10 is the input which
selects us.

```C++
+++SPI_SLAVE+++
```

The function is executed in the irq handler.  As sending and receiving happens at
the same time, the result is sent together with the _next_ byte.

If you can't answer immediately use buffers instead:

```C++
+++SPI_SLAVE_BUFFER+++
```

All settings:

```C++
+++SPI_SLAVE_CONFIG+++
```

The master must not be faster than F_CPU / 4, and it has to wait between two
bytes until the irq handler has finished: 100 cycles are usually enough, but the
irq handlers of the clock or the uart may delay it.

`is_selected()` returns the state of pin 10.  If you need to know when a new
message starts, use a [pin irq](README_PIN_IRQS.md) for it.


## What was tested?

Master and slave are tested in the simulator, which ignores mode and frequency.
Nothing has been tested on a real avr yet.
