# DHT22 and DHT11

Sensors for humidity and temperature:

<!-- snippet: doc/code/src/example_dht.cpp dht_ex -->
```C++
using namespace alibvr;

typedef dht::Sensor<PIN_D4> Sensor;  // A DHT22
typedef uart::Uart<{}> Serial;

uint32_t measure(uint32_t) {
  if (const auto result = Sensor::read()) {
    Serial::print(text::decimal<1>(result->temperature), " C, ",
                  text::decimal<1>(result->humidity), " %\r\n");
  } else {
    Serial::print("no answer\r\n");
  }
  return clock::ms_to_units<2500>();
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

The sensor is connected with a single pin.  Any pin is possible, but every sensor needs
its own.  (It isn't a 1-Wire device.)

`read()` returns a `std::optional`: either both values, or nothing if there is no sensor
or if the checksum is wrong.

<!-- snippet: src/dht.h dht_measurement -->
```C++
struct Measurement {
  /// @brief In 1/10 °C: 215 is 21.5 °C
  int16_t temperature;
  /// @brief In 1/10 %: 423 is 42.3 %
  uint16_t humidity;
};
```
<!-- end snippet -->

`text::decimal<1>(215)` (`decimal.h`) prints 21.5.


## Settings

<!-- snippet: src/dht.h dht_config -->
```C++
enum class Type : uint8_t {
  Dht22,  // white, also called AM2302
  Dht11   // blue
};

struct Config {
  Type type = Type::Dht22;

  /// @brief The sensor needs a pull up resistor with 5 - 10 kOhm.  Most modules
  /// already have one.  The internal one is only good enough for short cables.
  bool internal_pull_up = true;
};
```
<!-- end snippet -->

For the blue DHT11: `dht::Sensor<PIN_D4, {.type = dht::Type::Dht11}>`


## Rules

* Wait 2 seconds between two calls of `read()`, also after switching on the sensor.
* The sensor sends the result of the _previous_ measurement, and then starts a new one.  If
  you only ask once per hour, call `read()` twice, with a pause of 2 seconds.
* `read()` waits until everything has been received: 7 ms, with a DHT11 25 ms.
* The internal pull up is only good enough for short cables.  Otherwise use 5 - 10 kOhm.
  Most modules already have a resistor.


## Irqs

A bit is a pulse with either 26 or 70 µs.  An irq handler at the wrong time would make a
short one look like a long one.  Therefore irqs are disabled:

| `F_CPU` | Irqs are disabled | Effect |
| ------- | ----------------- | ------ |
| > 3 MHz | up to 100 µs for every bit, with a break after each | Works with the clock, and with the uart up to 115200 baud |
| 1 - 3 MHz | up to 5.4 ms | The clock stays correct, but the uart might lose received bytes |

The break is long enough for irq handlers which need less than 40 µs.  A longer one
destroys the result.  This is found by the checksum, just try it again 2 seconds later.

`F_CPU` must be at least 1 MHz.


## What was tested?

Both types were tested in the simulator with 1, 8 and 16 MHz, with the shortest and the
longest times from the datasheet, with negative temperatures, errors, a missing sensor, and
with another irq every 100 µs.  Nothing has been tested on a real avr yet.
