# Modbus

A slave (server) for the serial interface.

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

Supports the protocols RTU and ASCII, and the functions 1 - 6, 15 and 16.  Those are
all functions which read or write coils, inputs and registers.


## Settings

<!-- snippet: src/modbus.h modbus_config -->
```C++
struct Config {
  /// @brief The address of this slave: 1 - 247
  uint8_t address = 1;

  Protocol protocol = Protocol::Rtu;

  uint32_t baud = 19200;
  alibvr::uart::Parity parity = alibvr::uart::Parity::Even;
  /// @brief The specification demands 2 stop bits without parity, but nearly
  /// nobody does it.
  uint8_t stop_bits = 1;
  uint16_t max_baud_error = 25;  // in 1/1000

  /// @brief Switches the transmitter on (true) or off (false).  Necessary for
  /// RS485.
  void (*tx_active_task)(bool) = nullptr;

  /// @brief The size of the longest request and response in bytes.  256 is the
  /// maximum of the specification.  Every register needs 2 bytes, plus up to 9
  /// for everything else.
  uint16_t buffer = 256;
};
```
<!-- end snippet -->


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

<!-- snippet: doc/code/src/modbus_examples.cpp modbus_function -->
```C++
uint16_t get_brightness() { return Pwm::B::get(); }
bool set_brightness(uint16_t value) {
  if (value > 255) return false;  // The master gets an error (illegal data value).
  Pwm::B::set(value);
  return true;
}
```
<!-- end snippet -->

If you use a function for `get`, but not for `set`, the master can only read it.

The compiler verifies types, and that no address is used more than once.


## RS485

Most transceivers can't send and receive at the same time.  `tx_active_task` switches
between both:

<!-- snippet: doc/code/src/modbus_examples.cpp modbus_rs485 -->
```C++
typedef modbus::Slave<
  {
    .address = 7,
    .protocol = modbus::Protocol::Ascii,
    .baud = 9600,
    .tx_active_task = [](bool on) { PIN_D2::PORT = on; },  // DE and /RE
    .buffer = 64
  },
  modbus::Register<0, get_brightness, set_brightness>,
  modbus::InputRegister<0, &temperature>,
  modbus::DiscreteInput<0, &alarms>  // 0 - 11
> Modbus;
ALIBVR_MODBUS(Modbus);
```
<!-- end snippet -->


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


`turn_off()` finishes the current answer, and turns the uart off.


## Size

The example at the top needs 2120 bytes of flash and 291 bytes of RAM.  256 of
those are the buffer.  If your master never reads many registers at once, use a smaller
one.


## What was tested?

All functions, both protocols, `tx_active_task` and errors are tested in the simulator.
Nothing has been tested with a real avr and master yet.
