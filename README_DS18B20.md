# DS18B20 and 1-Wire

The DS18B20 is a temperature sensor.  It is connected with only one pin:

<!-- snippet: doc/code/src/example_ds18b20.cpp ds18b20_ex -->
```C++
using namespace alibvr;

typedef onewire::Bus<PIN_D4> Bus;
typedef ds18b20::Sensors<Bus> Sensor;
typedef uart::Uart<{}> Serial;

uint32_t measure(uint32_t) {
  if (!Sensor::is_finished()) return clock::ms_to_units<10>();
  // The result of the measurement which was started last time
  if (const auto temperature = Sensor::read()) {
    Serial::print(text::decimal<1>(temperature->tenths()), " C\r\n");
  }
  if (Sensor::start() != onewire::Result::Ok) Serial::print("no sensor\r\n");
  return Sensor::measurement_units;
}
ALIBVR_TASK(measure);

int main() {
  Sensor::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The data pin needs a pull up resistor with 4.7 kOhm (to VCC).  Any pin of the avr is
possible, and more than one sensor can be connected to the same pin.


## Measuring

A measurement needs up to 750 ms.  Your program doesn't have to wait:

* `start()` starts a measurement.
* `is_finished()` compares the time with the [system clock](README_CLOCK.md).  A task which
  returns `measurement_units` is started again after the measurement has finished.
* `read()` returns a `std::optional`: either the temperature, or nothing.

There is no temperature if the measurement hasn't finished, if there is no sensor, or if
the checksum is wrong.  A sensor which has lost its power would return 85 °C.  `read()`
recognizes this and returns nothing.

`Temperature` has the exact value in 1/16 °C (`sixteenths`), and the functions `tenths()`
and `degrees()`.  `text::decimal<1>(215)` (`decimal.h`) prints 21.5.

Less precise measurements are faster: `Sensors<Bus, Resolution::Bits9>`

<!-- snippet: src/ds18b20.h ds18b20_resolution -->
```C++
enum class Resolution : uint8_t {
  Bits9,   // 0.5 °C, 100 ms
  Bits10,  // 0.25 °C, 200 ms
  Bits11,  // 0.125 °C, 400 ms
  Bits12   // 0.0625 °C, 800 ms
};
```
<!-- end snippet -->

Those times are 7% longer than in the datasheet, because the internal oscillator of the avr
isn't precise.


## More than one sensor

Without an address there must be exactly one sensor, and nothing else, on the bus.
Otherwise every sensor is selected by its address:

<!-- snippet: doc/code/src/ds18b20_examples.cpp ds18b20_many -->
```C++
typedef ds18b20::Sensors<Bus, ds18b20::Resolution::Bits10> Sensors;

constexpr onewire::Address inside{0x28, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x56};
constexpr onewire::Address outside{0x28, 0x11, 0x22, 0x33, 0x44, 0x55, 0x67, 0x08};

bool is_warmer_outside() {
  if (Sensors::start() != onewire::Result::Ok) return false;  // all at once
  while (!Sensors::is_finished());
  const auto a = Sensors::read(inside);
  const auto b = Sensors::read(outside);
  return a && b && *b > *a;
}
```
<!-- end snippet -->

`start(address)` only starts one of them.

The address is stored in the sensor and can't be changed:

<!-- snippet: src/onewire.h onewire_address -->
```C++
struct Address {
  /// @brief The family, 6 bytes serial number, and the checksum.
  uint8_t bytes[8];

  /// @brief The type of the device.  For instance 0x28: DS18B20
  constexpr uint8_t family() const { return bytes[0]; }
  constexpr bool is_valid() const { return family() != 0 && crc8(bytes) == 0; }
  constexpr bool operator==(const Address&) const = default;
};
```
<!-- end snippet -->

This is how to find it:

<!-- snippet: doc/code/src/ds18b20_examples.cpp onewire_search -->
```C++
void print_all_devices() {
  Bus::Search search;
  while (const auto address = search.next()) {
    for (const uint8_t c : address->bytes) Serial::print(text::Hex(c), ' ');
    Serial::print(ds18b20::Sensors<Bus>::is_sensor(*address) ? "DS18B20\r\n" : "\r\n");
  }
  if (search.result() != onewire::Result::Ok) Serial::print("error\r\n");
}
```
<!-- end snippet -->


## 1-Wire

The bus can be used for other devices as well.  The first byte of the address is the type
of the device.

<!-- snippet: doc/code/src/ds18b20_examples.cpp onewire_raw -->
```C++
// A switch (DS2413).  Sends the new state, the inverted state, and reads the answer.
bool set_switch(const onewire::Address& address, uint8_t state) {
  if (Bus::select(address) != onewire::Result::Ok) return false;
  Bus::write(0x5A);
  Bus::write(state);
  Bus::write(~state);
  return Bus::read() == 0xAA;
}
```
<!-- end snippet -->

Every command starts with `select(address)`, or with `select_all()`.  Most functions return
a `Result`:

<!-- snippet: src/onewire.h onewire_result -->
```C++
enum class [[nodiscard]] Result : uint8_t {
  Ok,
  /// @brief Nobody has responded.
  NoDevice,
  /// @brief The bus is always low: there is a short circuit, or the pull up
  /// resistor is missing.
  BusError,
  /// @brief Something was received, but it is wrong.
  WrongChecksum
};
```
<!-- end snippet -->

`onewire::crc8(bytes)` calculates the checksum.  The result is 0, if the last byte is the
checksum of the others.


## Settings of the bus

<!-- snippet: src/onewire.h onewire_config -->
```C++
struct Config {
  /// @brief The bus needs a pull up resistor with 4.7 kOhm.  The internal one
  /// (20 - 50 kOhm) is only good enough for one device with a very short cable.
  bool internal_pull_up = false;

  /// @brief At least one device isn't connected to VCC (its VDD pin is connected to
  /// GND).  The avr then switches the pin to VCC while the device needs power.
  bool parasite_power = false;
};
```
<!-- end snippet -->

The sensor also works without a connection to VCC ("parasite power").  It then takes the
power from the data pin, and the avr has to help while the sensor measures:

<!-- snippet: doc/code/src/ds18b20_examples.cpp onewire_parasite -->
```C++
typedef onewire::Bus<PIN_D4, {.parasite_power = true}> Bus;
```
<!-- end snippet -->

This is only good for a few sensors, and nothing else is possible on the bus until the
measurement has finished.  If you have the choice connect VCC.


## Rules

* The functions wait until everything has been transferred.  `start()` needs 6 ms and
  `read()` 7 ms.  With an address it's 16 ms and 12 ms.
* Irqs are disabled for at most 70 µs.  This is short enough for the clock and the uart.
* `F_CPU` must be at least 1 MHz.
* Only the DS18B20 (family 0x28) is supported.  The old DS18S20 (0x10) has a different
  format.
* Many cheap sensors are copies.  Some of them ignore the resolution: `read()` then never
  returns anything, unless you use `Resolution::Bits12`.


## What was tested?

One, many, wrong and missing sensors were tested in the simulator, with 1, 8 and 16 MHz.
The simulated sensors use the shortest and the longest times from the datasheet, and report
every pulse with a wrong length.  Nothing has been tested on a real avr yet.
