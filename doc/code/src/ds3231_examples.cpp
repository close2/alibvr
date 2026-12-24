#define F_CPU 8000000

#include "ds3231.h"
#include "pin_irqs.h"
#include "power.h"

using namespace alibvr;

typedef twi::Master<> Bus;
typedef ds3231::Clock<Bus> Rtc;

// [ds3231_set]
twi::Result set_time() {
  constexpr ds3231::DateTime start = {.year = 2026, .month = 12, .day = 24, .hour = 18};
  static_assert(start.is_valid() && start.weekday() == 4);  // Thursday
  return Rtc::set(start);
}
// [ds3231_set]

// [ds3231_compare]
bool is_open(const ds3231::DateTime& now) {
  return now.weekday() <= 5 && now.hour >= 8 && now.hour < 17;
}
// [ds3231_compare]

// [ds3231_spaceship]
constexpr ds3231::DateTime new_year = {.year = 2027};
bool is_next_year(const ds3231::DateTime& now) { return now >= new_year; }
// [ds3231_spaceship]

// [ds3231_alarm]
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
// [ds3231_alarm]

void water_the_flowers() {
  if (const auto now = Rtc::now()) PIN_B1::PORT = is_open(*now) && !is_next_year(*now);
}

int main() {
  Bus::init();
  if (set_time() == twi::Result::Ok) run();
}
ALIBVR_IRQS();
