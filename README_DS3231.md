# Clock with battery (DS3231)

A precise clock (about one minute per year), which continues to run without power.  It is
connected with [I2C](README_TWI.md):

<!-- snippet: doc/code/src/example_ds3231.cpp ds3231_ex -->
```C++
using namespace alibvr;

typedef twi::Master<> Bus;
typedef ds3231::Clock<Bus> Rtc;
typedef uart::Uart<{}> Serial;

int main() {
  Bus::init();
  Serial::init();
  if (Rtc::has_lost_time()) {
    // Good enough, if the program is started immediately after compiling it.
    if (Rtc::set(ds3231::build_time(__DATE__, __TIME__)) != twi::Result::Ok) {
      Serial::print("can't set the clock\r\n");
    }
  }
  for (;;) {
    if (const auto t = Rtc::now()) {
      Serial::print(t->day, '.', t->month, '.', t->year, ' ', t->hour, ':', t->minute, "\r\n");
    } else {
      Serial::print("no clock\r\n");
    }
    _delay_ms(1000);
  }
}
```
<!-- end snippet -->

`build_time(__DATE__, __TIME__)` is the time when the program was compiled.


## Time

<!-- snippet: src/ds3231.h ds3231_date_time -->
```C++
struct DateTime {
  uint16_t year = 2000;  // 2000 - 2099
  uint8_t month = 1;     // 1 - 12
  uint8_t day = 1;       // 1 - 31
  uint8_t hour = 0;      // 0 - 23
  uint8_t minute = 0;    // 0 - 59
  uint8_t second = 0;    // 0 - 59

  /// @brief 1 (Monday) - 7 (Sunday)
  constexpr uint8_t weekday() const;
  /// @brief False for a date which doesn't exist, for instance February 30.
  constexpr bool is_valid() const;

  constexpr auto operator<=>(const DateTime&) const = default;
};
```
<!-- end snippet -->

`now()` returns a `std::optional`: nothing if the clock doesn't answer.

`set(time)` doesn't verify the time.  Use `is_valid()`, if somebody enters it with buttons.
The weekday is calculated, you can't set it:

<!-- snippet: doc/code/src/ds3231_examples.cpp ds3231_set ds3231_compare -->
```C++
twi::Result set_time() {
  constexpr ds3231::DateTime start = {.year = 2026, .month = 12, .day = 24, .hour = 18};
  static_assert(start.is_valid() && start.weekday() == 4);  // Thursday
  return Rtc::set(start);
}
// ...
bool is_open(const ds3231::DateTime& now) {
  return now.weekday() <= 5 && now.hour >= 8 && now.hour < 17;
}
```
<!-- end snippet -->

`has_lost_time()` returns true if the clock was stopped since the last `set()`: it is new,
or the battery is empty.  It returns false if the clock doesn't answer, so that a bad
connection never causes a correct time to be replaced.

`now()` returns nothing if there is no answer, or if the result isn't a valid date.

The clock doesn't know anything about daylight saving time.  It is easier to always use
winter time or UTC, and add an hour when you show it.


## Alarms

An alarm changes the pin INT/SQW of the clock to low, until you call `clear_alarm()`.  The
pin needs a pull up resistor.

The avr sleeps (with less than 1 µA) until 6:30:

<!-- snippet: doc/code/src/ds3231_examples.cpp ds3231_alarm -->
```C++
typedef PIN_D2 ClockPin;  // Connected with INT/SQW
void wake_up() {}
typedef pin_irqs::Change<wake_up, ClockPin> WakeUp;
ALIBVR_PIN_IRQ(WakeUp);

void water_the_flowers();

void run() {
  ClockPin::setToInput(ports::PullUp::On);
  WakeUp::enable();
  // Every day at 6:30.  Every::Hour would only compare minute and second.
  if (Rtc::set_alarm<ds3231::Every::Day>(6, 30) != twi::Result::Ok) return;
  for (;;) {
    power::power_down_until([] { return !ClockPin::PIN; });
    water_the_flowers();
    if (Rtc::clear_alarm() != twi::Result::Ok) return;
  }
}
```
<!-- end snippet -->

Without the pin, `is_alarm()` asks the clock.

<!-- snippet: src/ds3231.h ds3231_every -->
```C++
enum class Every : uint8_t {
  // The number of registers which are compared.
  Second = 0,
  /// @brief If the second is the same.
  Minute = 1,
  /// @brief If minute and second are the same.
  Hour = 2,
  /// @brief If hour, minute and second are the same.
  Day = 3
};
```
<!-- end snippet -->

Instead of alarms the pin can be a precise clock signal: `start_square_wave(Frequency::Hz1)`,
`Hz1024`, `Hz4096` or `Hz8192`.  `turn_off_output()` turns off both.


## Temperature

`temperature()` returns 1/4 °C.  It is only measured every 64 seconds, and the precision
is ±3 °C.


## DS1307

This older and less precise clock has the same address.  Only use `now()` and `set()`,
which also starts it.  All other functions read and write its memory instead of the
registers, which a DS1307 doesn't have.  Even `set()` changes the byte 0x0F of the memory.


## What was tested?

Everything is tested with a simulated clock, which also checks the values.  The
calculation of the weekday is tested for all days from 2000 to 2099.  Nothing has been
tested with a real clock yet.  A DS1307 wasn't tested at all.
