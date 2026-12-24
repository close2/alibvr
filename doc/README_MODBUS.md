# Modbus

A slave (server) for the serial interface.

```C++
+++MODBUS_EX+++
```

Supports the protocols RTU and ASCII, and the functions 1 - 6, 15 and 16.  Those are
all functions which read or write coils, inputs and registers.


## Settings

```C++
+++MODBUS_CONFIG+++
```


## Data

The first argument is always the address, starting with 0.  (Many programs show the
address + 1, or add 40001.)

| Class | Type | Master may | Functions |
| ----- | ---- | ---------- | --------- |
| `Register<address, get, set>` | `uint16_t`, `int16_t` | read, write | 3, 6, 16 |
| `InputRegister<address, get>` | `uint16_t`, `int16_t` | read | 4 |
| `Coil<address, get, set>` | `bool` | read, write | 1, 5, 15 |
| `DiscreteInput<address, get>` | `bool` | read | 2 |

`get` is one of:

* `&variable`: The master directly accesses your variable.
* `&array`: Every element has its own address.
* A function or lambda, which returns the value.

`set` is a function.  It isn't necessary for variables and arrays.  If it returns a
`bool`, `false` rejects the value:

```C++
+++MODBUS_FUNCTION+++
```

If you use a function for `get`, but not for `set`, the master can only read it.

The compiler verifies types, and that no address is used more than once.


## RS485

Most transceivers can't send and receive at the same time.  `tx_active_task` switches
between both:

```C++
+++MODBUS_RS485+++
```


## How it works

* The uart is controlled by irq handlers.  They only store bytes.
* `ALIBVR_MODBUS` registers a task.  Requests are executed, and your functions are
  called, by `ALIBVR_EXEC_TASKS`.  You don't need `volatile`.
* RTU: a request has ended after a silence of 3.5 characters (1.75 ms above 19200 baud).
  If your other tasks need much longer, the master might give up.
* Requests with a wrong checksum, parity errors, or for other slaves are ignored.
* If a request writes many values, all addresses are verified first.  Either
  everything or nothing is written.  The only exception: one of your functions
  rejects its value.
* Broadcasts (address 0) are executed, but not answered.

`modbus.h` starts the [system clock](README_CLOCK.md), and is the only user of the
uart.  It works together with [sleeping](README_TASKS.md#sleeping).


## Size

The example at the top needs 2120 bytes of flash and 291 bytes of RAM.  256 of
those are the buffer.  If your master never reads many registers at once, use a smaller
one.


## What was tested?

All functions, both protocols, `tx_active_task` and errors are tested in the simulator.
Nothing has been tested with a real avr and master yet.
