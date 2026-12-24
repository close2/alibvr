# TWI / I2C

```C++
+++TWI_EX+++
```

"Two wire interface" is the name Atmel uses for I2C.  All devices are connected
with the same two pins: `PIN_SDA` (18, C4) and `PIN_SCL` (19, C5).  Both need a
pull up resistor.  The internal ones are often good enough for short cables and
100 kHz.  Otherwise use 4.7 kOhm.


## Settings

```C++
+++TWI_CONFIG+++
```

The highest possible frequency is F_CPU / 16: an avr with 1 MHz can't reach
100 kHz.


## Devices with registers

This is nearly every sensor.  `Device<Bus, address>` has the functions:

* `read_register<type>(number)` returns a `std::optional`: either the value, or
  nothing if there was an error.  Without `<type>` it is a `uint8_t`.
* `write_register<type>(number, value)`
* `read_registers(first, bytes)` fills an array.
* `is_present()`

```C++
+++TWI_WRITE+++
```

If a register has more than one byte, most devices send the most significant byte
first.  For all others use `Device<Bus, address, std::endian::little>`.

**Addresses** have 7 bits.  If the datasheet of your device shows two addresses
(one for reading and one for writing) or one above 0x7F, divide it by 2.  Or look
for all devices:

```C++
+++TWI_SCAN+++
```


## Everything else

`Bus::write(address, bytes)`, `Bus::read(address, bytes)` and
`Bus::write_read(address, tx, rx)` transfer any number of bytes:

```C++
+++TWI_RAW+++
```


## Errors

All functions wait until they are finished, and return a `Result`.  The compiler
warns if you ignore it.

```C++
+++TWI_RESULT+++
```

None of the functions waits forever.  After a timeout the bus is freed with
`recover()`:  if the avr is restarted in the middle of a transfer, the device
still wants to finish it and blocks the bus.  Many programs hang in this case
until somebody turns off the power.


## The avr as slave

```C++
+++TWI_SLAVE+++
```

All functions are executed in the irq handler:

```C++
+++TWI_SLAVE_CONFIG+++
```

The master automatically waits until the irq handler has finished.  There are no
problems if your program disables irqs for a short time.

An avr can't be master and slave at the same time, and a second master on the
same bus isn't supported.


## What was tested?

The master is tested in the simulator with an eeprom.  Only the logic of the
slave is tested (which function is called for which status), because the
simulator doesn't support it well enough.  Nothing has been tested on a real avr
yet.
