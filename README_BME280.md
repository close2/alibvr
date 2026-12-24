# Temperature, pressure and humidity (BME280, BMP280)

Connected with [I2C](README_TWI.md):

<!-- snippet: doc/code/src/example_bme280.cpp bme280_ex -->
```C++
using namespace alibvr;

typedef twi::Master<> Bus;
typedef bme280::Sensor<Bus> Sensor;
typedef uart::Uart<{.tx_buffer = 63}> Serial;
ALIBVR_UART(Serial);

uint32_t measure(uint32_t) {
  static bool is_started = false;
  if (is_started) {
    if (const auto v = Sensor::read()) {
      Serial::print(v->temperature / 100, " C, ", v->pressure / 100, " hPa, ",
                    v->humidity / 100, " %\r\n");
    }
  }
  is_started = !is_started && Sensor::start() == twi::Result::Ok;
  return is_started ? clock::ms_to_units<Sensor::duration_ms>() : clock::ms_to_units<10000>();
}
ALIBVR_TASK(measure);

int main() {
  Bus::init();
  Serial::init();
  if (Sensor::init() != twi::Result::Ok) Serial::print("no sensor\r\n");
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The BMP280 is the same sensor without humidity.  `init()` detects which one it is.  Many
shops sell a BMP280 as BME280: if the humidity is always 0, you have found out why.


## Measure

1. `start()` starts a measurement, and returns immediately.
2. Wait `duration_ms`, or until `is_measuring()` returns false.
3. `read()` returns the values, or nothing if the sensor doesn't answer.

Don't call `read()` before the first measurement has finished.

<!-- snippet: src/bme280.h bme280_values -->
```C++
struct Values {
  int16_t temperature;  // 1/100 °C
  uint32_t pressure;    // Pa (100 Pa = 1 hPa = 1 mbar).  0 if it is Off.
  uint16_t humidity;    // 1/100 %.  0 if it is Off, or if this is a BMP280.
};
```
<!-- end snippet -->

The temperature -5.25 °C is -525.  `temperature / 100` is -5.


## Settings

<!-- snippet: src/bme280.h bme280_config -->
```C++
/// @brief How often a value is measured to get one result.  More is slower and
/// has less noise.
enum class Oversampling : uint8_t { Off, X1, X2, X4, X8, X16 };

/// @brief Slows down changes of temperature and pressure.  For instance to ignore
/// a slammed door.
enum class Filter : uint8_t { Off, X2, X4, X8, X16 };

enum class Mode : uint8_t {
  /// @brief Sleeps until start() is called, and measures once.
  Forced = 0b01,
  /// @brief Measures again and again, with a pause in between.
  Normal = 0b11
};

/// @brief The pause.  The BMP280 waits 2 s instead of Ms10, and 4 s instead of Ms20.
enum class Pause : uint8_t { Us500, Ms62, Ms125, Ms250, Ms500, Ms1000, Ms10, Ms20 };

struct Config {
  /// @brief 0x76 if SDO is connected with GND, 0x77 if it is connected with Vcc.
  uint8_t address = 0x76;
  Mode mode = Mode::Forced;
  Oversampling temperature = Oversampling::X1;  // must not be Off
  Oversampling pressure = Oversampling::X1;
  Oversampling humidity = Oversampling::X1;
  Filter filter = Filter::Off;
  /// @brief Only used by Mode::Normal.
  Pause pause = Pause::Ms1000;
  /// @brief Calculates the pressure with 64 bits.  Without it there are rounding
  /// errors of up to 7 Pa.  Needs 1100 bytes of flash.
  bool precise_pressure = false;
};
```
<!-- end snippet -->

The defaults are good for a weather station, which measures once per minute.  The sensor
sleeps in between, and doesn't heat itself.

With `Mode::Normal` it measures without the avr, and there is no `start()`:

<!-- snippet: doc/code/src/bme280_examples.cpp bme280_weather -->
```C++
using namespace bme280;

// Measures every second.  read() always returns the last result.
typedef Sensor<Bus, {
  .address = 0x77,
  .mode = Mode::Normal,
  .temperature = Oversampling::X2,
  .pressure = Oversampling::X16,
  .humidity = Oversampling::Off,
  .filter = Filter::X16,
  .pause = Pause::Ms1000,
  .precise_pressure = true
}> Barometer;
```
<!-- end snippet -->

Turn off what you don't need.  This makes the program smaller.


## Rules

* The pressure is the one at your location.  Weather reports show the pressure at sea
  level: add about 12 hPa per 100 m.
* The sensor itself has an error of up to 1 hPa, 1 °C and 3 %.  Differences are much more
  precise: one floor of a house is about 0.35 hPa.
* If only the sensor loses its power for a short time it forgets the settings, and the humidity is
  wrong until you call `init()` again.  `read()` can't detect this.
* Never connect the sensor with 5V, unless there is a voltage regulator on the board.  If the
  avr runs with 5V, set `.internal_pull_up = false` for the bus.


## What was tested?

The driver is tested with a simulated sensor.  The results are compared with the
floating point formulas of the datasheet, with two sets of calibration values, from -40 to
85 °C, and with the example in the datasheet.  The biggest differences were 6 Pa (1 Pa with
`.precise_pressure`), 0.01 °C and 0.01 %.  Nothing has been tested with a real sensor yet.
