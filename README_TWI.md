# TWI / I2C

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

"Two wire interface" is the name Atmel uses for I2C.  All devices are connected
with the same two pins: `PIN_SDA` (18, C4) and `PIN_SCL` (19, C5).  Both need a
pull up resistor.  The internal ones are often good enough for short cables and
100 kHz.  Otherwise use 4.7 kOhm.


## Settings

<!-- snippet: src/twi.h twi_config -->
```C++
struct Config {
  /// @brief In Hz.  Usually 100000 or 400000.  The real frequency is never
  /// higher.
  uint32_t frequency = 100000;

  /// @brief The internal pull ups are too weak (20 - 50 kOhm) for long cables.
  /// Disable them, if the devices only accept 3.3V.
  bool internal_pull_up = true;

  /// @brief How long to wait for a single byte.  Devices are allowed to slow
  /// down the master.
  uint16_t timeout_us = 5000;
};
```
<!-- end snippet -->

The highest possible frequency is F_CPU / 16: an avr with 1 MHz can't reach
100 kHz.


## Devices with registers

[Recipes for I2C chips](README_I2C_RECIPES.md) contains examples for many chips.

This is nearly every sensor.  `Device<Bus, address>` has the functions:

* `read_register<type>(number)` returns a `std::optional`: either the value, or
  nothing if there was an error.  Without `<type>` it is a `uint8_t`.
* `write_register<type>(number, value)`
* `read_registers(first, bytes)` fills an array.
* `is_present()`

<!-- snippet: doc/code/src/twi_examples.cpp twi_write -->
```C++
typedef twi::Master<{.frequency = 400000}> Bus;
typedef twi::Device<Bus, 0x68> Rtc;  // A clock (DS1307)

twi::Result start_clock() {
  // Register 0 contains the seconds.  The highest bit stops the clock.
  return Rtc::write_register(0, 0);
}

bool read_time(uint8_t (&seconds_minutes_hours)[3]) {
  return Rtc::read_registers(0, seconds_minutes_hours) == twi::Result::Ok;
}
```
<!-- end snippet -->

If a register has more than one byte, most devices send the most significant byte
first.  For all others use `Device<Bus, address, std::endian::little>`.

**Addresses** have 7 bits.  If the datasheet of your device shows two addresses
(one for reading and one for writing) or one above 0x7F, divide it by 2.  Or look
for all devices:

<!-- snippet: doc/code/src/twi_examples.cpp twi_scan -->
```C++
void print_all_devices() {
  for (uint8_t address = 0x08; address < 0x78; address++) {
    if (Bus::is_present(address)) Serial::print(text::Hex(address), "\r\n");
  }
}
```
<!-- end snippet -->


## Everything else

`Bus::write(address, bytes)`, `Bus::read(address, bytes)` and
`Bus::write_read(address, tx, rx)` transfer any number of bytes:

<!-- snippet: doc/code/src/twi_examples.cpp twi_raw -->
```C++
// An eeprom with 16 bit addresses.
std::optional<uint8_t> read_eeprom(uint16_t address) {
  const uint8_t tx[] = {uint8_t(address >> 8), uint8_t(address)};
  uint8_t rx[1];
  if (Bus::write_read(0x50, tx, rx) != twi::Result::Ok) return {};
  return rx[0];
}
```
<!-- end snippet -->


## Errors

All functions wait until they are finished, and return a `Result`.  The compiler
warns if you ignore it.

<!-- snippet: src/twi.h twi_result -->
```C++
enum class [[nodiscard]] Result : uint8_t {
  Ok,
  /// @brief Nobody has responded to the address.
  NoDevice,
  /// @brief The device didn't accept all bytes.
  Nack,
  /// @brief There is a short circuit, or another master.
  BusError,
  /// @brief A device blocks the bus, or the pull up resistors are missing.
  Timeout
};
```
<!-- end snippet -->

None of the functions waits forever.  After a timeout the bus is freed with
`recover()`:  if the avr is restarted in the middle of a transfer, the device
still wants to finish it and blocks the bus.  Many programs hang in this case
until somebody turns off the power.


## The avr as slave

<!-- snippet: doc/code/src/twi_examples.cpp twi_slave -->
```C++
// Behaves like a sensor with 8 registers.
volatile uint8_t registers[8];
uint8_t number;  // The register which is used next
bool is_number;  // The first byte is the number of the register.

typedef twi::Slave<{
  .address = 0x42,
  .on_start = [](bool is_read) { is_number = !is_read; },
  .on_receive = [](uint8_t c) {
    if (is_number) number = c;
    else registers[number++ % 8] = c;
    is_number = false;
  },
  .on_request = []() -> uint8_t { return registers[number++ % 8]; }
}> Slave;
ALIBVR_TWI_SLAVE(Slave);
```
<!-- end snippet -->

All functions are executed in the irq handler:

<!-- snippet: src/twi.h twi_slave_config -->
```C++
struct SlaveConfig {
  uint8_t address = 0;
  /// @brief Also react if the master sends something to everybody (address 0).
  bool general_call = false;
  bool internal_pull_up = true;

  /// @brief The master wants to send bytes (is_read is false), or to receive
  /// them (is_read is true).
  void (*on_start)(bool is_read) = nullptr;
  /// @brief The master has sent a byte.
  void (*on_receive)(uint8_t) = nullptr;
  /// @brief The master wants to have the next byte.
  uint8_t (*on_request)() = nullptr;
  /// @brief The master has finished.
  void (*on_stop)() = nullptr;
};
```
<!-- end snippet -->

The master automatically waits until the irq handler has finished.  There are no
problems if your program disables irqs for a short time.

An avr can't be master and slave at the same time, and a second master on the
same bus isn't supported.


## What was tested?

The master is tested in the simulator with an eeprom.  Only the logic of the
slave is tested (which function is called for which status), because the
simulator doesn't support it well enough.  Nothing has been tested on a real avr
yet.
