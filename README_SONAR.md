# Distance sensor (HC-SR04)

Measures the distance with ultrasound:

<!-- snippet: doc/code/src/example_sonar.cpp sonar_ex -->
```C++
using namespace alibvr;

typedef sonar::Sonar<{.trigger = PIN_B1(), .echo = PIN_D3()}> Sonar;
ALIBVR_SONAR(Sonar);
typedef uart::Uart<{}> Serial;

uint32_t measure(uint32_t) {
  // The result of the measurement which was started last time
  if (const auto distance = Sonar::read()) Serial::print(*distance, " mm\r\n");
  Sonar::start();
  return clock::ms_to_units<100>();
}
ALIBVR_TASK(measure);

int main() {
  Sonar::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The module sends a short sound, and its echo pin is high until the sound comes back.  A
[pin change irq](README_PIN_IRQS.md#change) measures this time with the
[system clock](README_CLOCK.md).  Your program never has to wait:

* `start()` starts a measurement.  It returns `false` and does nothing if the previous one
  was less than `pause_ms` ago.
* `read()` returns the distance in mm.  There is none if nothing is close enough, or if the
  measurement hasn't finished.
* `is_finished()` and `status()` tell you more:

<!-- snippet: src/sonar.h sonar_status -->
```C++
enum class Status : uint8_t {
  /// @brief Nothing has been measured yet.
  Idle,
  /// @brief The module was started, but hasn't answered yet.
  Waiting,
  /// @brief The sound is on its way.
  Measuring,
  /// @brief read() returns the distance.
  Ok,
  /// @brief Nothing is close enough, or the module hasn't answered.
  NoEcho
};
```
<!-- end snippet -->

The class must be registered with `ALIBVR_SONAR`.


## Settings

<!-- snippet: src/sonar.h sonar_config -->
```C++
struct Config {
  AnyPin trigger;
  AnyPin echo;

  /// @brief In mm.  Everything farther away is ignored.
  uint16_t max_distance = 4000;
  /// @brief The time between two measurements.  Otherwise the module might hear the
  /// echo of the previous one.
  uint16_t pause_ms = 60;
  /// @brief In m/s.  343 at 20 °C, 331 at 0 °C.
  uint16_t speed_of_sound = 343;
};
```
<!-- end snippet -->

Any pins are possible.  Several modules are several classes.  Don't start them at the same
time, or they hear each other.


## How precise is it?

The time is measured in units of the clock:

| `F_CPU` | One unit |
| ------- | -------- |
| 1 MHz   | 11 mm    |
| 8 MHz   | 1.4 mm   |
| 16 MHz  | 0.7 mm   |

This is more precise than the module, which is only good for about 3 mm.  Other irq
handlers may delay the measurement: 10 µs are 1.7 mm.  The speed of sound changes by 1.8%
if the temperature changes by 10 °C.  Set `speed_of_sound` if this is important.


## Rules

* The module needs 5 V.  If your avr uses 3.3 V, the echo pin needs a voltage divider.
* If nothing is close enough some modules wait up to 200 ms.  `start()` returns `false`
  until the echo pin is low again.  There are copies of the module which then stay high
  forever, until they are switched off.
* The echo pin uses the internal pull up.  Without a module `start()` always returns
  `false`.


## What was tested?

Distances between 2 cm and 4 m, a missing echo, and a module which doesn't answer were
tested in the simulator with 1, 8 and 16 MHz.  Nothing has been tested on a real avr yet.
