# Watchdog and power down


## Watchdog

Restarts the avr if your program hangs:

<!-- snippet: doc/code/src/example_watchdog.cpp watchdog_ex -->
```C++
using namespace alibvr;

typedef PIN_C1 ErrorLed;

int main() {
  ErrorLed::DDR = ports::DataDirection::Output;
  // Did the program hang the last time?
  ErrorLed::PORT = watchdog::reset_cause().watchdog;

  watchdog::enable(watchdog::Timeout::S1);
  for (;;) {
    // ...
    watchdog::reset();  // At least once every second.
  }
}
```
<!-- end snippet -->

* `enable(timeout)` starts the watchdog.
* `reset()` must be called before the time is over.
* `disable()`
* `restart()` restarts the avr immediately.
* `reset_cause()` tells you why the avr was started.

<!-- snippet: src/watchdog.h watchdog_timeout -->
```C++
enum class Timeout : uint8_t {
  Ms16, Ms32, Ms64, Ms125, Ms250, Ms500, S1, S2, S4, S8
};
```
<!-- end snippet -->

<!-- snippet: src/watchdog.h reset_cause -->
```C++
struct ResetCause {
  bool power_on;
  bool external;   // The reset pin
  bool brown_out;  // The voltage was too low
  bool watchdog;
};
```
<!-- end snippet -->

After a restart by the watchdog it is _still running_, with a timeout of 16 ms.  If your
program needs longer until the first `reset()`, the avr is restarted forever.  Including
`watchdog.h` prevents this: the watchdog is turned off before `main`.

`restart()` uses the watchdog as well: `reset_cause().watchdog` is also true afterwards.  If you
have to know the difference, remember it in the [eeprom](README_EEPROM.md) before.

`reset_cause()` is stored in the register `GPIOR2`.  Some boot loaders delete the
information.


## Power down

`ALIBVR_SLEEP_IF_IDLE` ([README_TASKS](README_TASKS.md#sleeping)) only stops the cpu.  In
power down everything is stopped, and the avr needs less than 1 µA:

<!-- snippet: doc/code/src/example_power.cpp power_ex -->
```C++
using namespace alibvr;

typedef PIN_C1 Led;

// Flashes every 4 seconds.  A battery lasts for years.
int main() {
  Led::DDR = ports::DataDirection::Output;
  for (;;) {
    Led::PORT = 1;
    power::power_down_for(watchdog::Timeout::Ms16);
    Led::PORT = 0;
    power::power_down_for(watchdog::Timeout::S4);
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

`power_down_for(timeout)` uses the watchdog to wake up.  You need `ALIBVR_IRQS();`,
because it is used with an irq.

`power_down_until(function)` waits for something else:

<!-- snippet: doc/code/src/power_examples.cpp power_button -->
```C++
volatile bool button_pressed = false;
typedef pin_irqs::Change<[] { button_pressed = true; }, PIN_D4> WakeUp;
ALIBVR_PIN_IRQ(WakeUp);

void sleep_until_button_is_pressed() {
  Serial::flush();  // The uart is stopped as well.
  button_pressed = false;
  WakeUp::enable();
  power::power_down_until([] { return bool(button_pressed); });
  WakeUp::disable();
}
```
<!-- end snippet -->

The function is tested after every irq.  This is the only correct way: if you test a
variable first and sleep afterwards, the irq might occur exactly in between, and the avr
sleeps forever.

Only those irqs wake the avr:

* pin changes, and `External` with `Edge::Low` ([README_PIN_IRQS](README_PIN_IRQS.md))
* the address of a [twi slave](README_TWI.md#the-avr-as-slave)
* the watchdog


## Rules

* The fuse `WDTON` must not be programmed (it isn't in new chips).  Otherwise the watchdog can't
  be turned off, and restarts the avr instead of waking it.
* The system clock and all timers stand still.  Tasks are executed later than
  expected.
* Call `flush()` of your [uart](README_UART.md) first.
* The adc is turned off, and on again afterwards.
* To reach less than 1 µA every input needs a defined state (a pull up is enough).


## What was tested?

Restarting, `reset_cause()` and `power_down_for()` are tested in the simulator, which
doesn't stop the timers.  Nothing has been tested on a real avr yet, and the current was
not measured: all numbers are from the datasheet.
