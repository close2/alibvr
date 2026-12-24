#include "check.h"
#include "ds3231.h"
#include "ports.h"

using namespace alibvr;
using namespace alibvr::ds3231;

// Known weekdays
static_assert(DateTime{2000, 1, 1}.weekday() == 6 && DateTime{2000, 2, 29}.weekday() == 2);
static_assert(DateTime{2000, 3, 1}.weekday() == 3 && DateTime{2001, 1, 1}.weekday() == 1);
static_assert(DateTime{2024, 2, 29}.weekday() == 4 && DateTime{2026, 12, 24}.weekday() == 4);
static_assert(DateTime{2099, 12, 31}.weekday() == 4);
// Every day after the first one is the next weekday.
static_assert([] {
  uint8_t expected = 6;
  for (uint16_t year = 2000; year < 2100; year++) {
    for (uint8_t month = 1; month <= 12; month++) {
      for (uint8_t day = 1; day <= 31; day++) {
        const DateTime t = {year, month, day};
        if (!t.is_valid()) continue;
        if (t.weekday() != expected) return false;
        expected = expected % 7 + 1;
      }
    }
  }
  return true;
}());

static_assert(_days_in_month(2026, 1) == 31 && _days_in_month(2026, 4) == 30 && _days_in_month(2026, 7) == 31);
static_assert(_days_in_month(2026, 8) == 31 && _days_in_month(2026, 9) == 30 && _days_in_month(2026, 12) == 31);
static_assert(!DateTime{2026, 2, 29}.is_valid() && DateTime{2028, 2, 29}.is_valid());
static_assert(!DateTime{.year = 1999}.is_valid() && !DateTime{.month = 13}.is_valid());
static_assert(!DateTime{.month = 0}.is_valid() && !DateTime{.day = 0}.is_valid() && !DateTime{.hour = 24}.is_valid());
static_assert(!DateTime{.minute = 60}.is_valid() && !DateTime{.second = 60}.is_valid() && !DateTime{.year = 2100}.is_valid());
static_assert(DateTime{2026, 1, 31} < DateTime{2026, 2, 1} && DateTime{.hour = 1} > DateTime{.minute = 59});
static_assert(build_time("Jan  2 2026", "03:04:05") == DateTime{2026, 1, 2, 3, 4, 5});
static_assert(build_time("Dec 31 2099", "23:59:58") == DateTime{2099, 12, 31, 23, 59, 58});
static_assert(build_time(__DATE__, __TIME__).is_valid());
static_assert(_to_bcd(59) == 0x59 && _from_bcd(0x59) == 59);

typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef Clock<Bus> Rtc;
typedef PIN_D2 Interrupt;

void wait(uint8_t tenths) {
  while (tenths--) __builtin_avr_delay_cycles(F_CPU / 10);
}

int main() {
  check::begin();
  Bus::init();
  Interrupt::setToInput(ports::PullUp::On);
  check::equal("no clock", Rtc::is_present() || Rtc::now() || Rtc::temperature(), false);
  check::equal("no clock: set", Rtc::set({}) == twi::Result::NoDevice, true);
  check::equal("no clock: lost time", Rtc::has_lost_time(), false);  // nobody knows
  check::equal("no clock: alarm", Rtc::is_alarm(), false);

  puts("RTC D2");
  check::equal("present", Rtc::is_present(), true);
  check::equal("new clock", Rtc::has_lost_time(), true);
  constexpr DateTime start = {2027, 12, 31, 23, 59, 58};
  check::equal("set", Rtc::set(start) == twi::Result::Ok, true);
  auto t = Rtc::now();
  check::equal("now", t && *t == start, true);
  puts("RTC REG 00 = 58 59 23 05 31 12 27");  // Friday
  puts("RTC REG 0E = 1C 08");  // the oscillator stop flag was cleared, 32 kHz not changed
  check::equal("hasn't lost time", Rtc::has_lost_time(), false);
  wait(25);
  t = Rtc::now();
  check::equal("new year", t && *t == DateTime{2028, 1, 1, 0, 0, 0}, true);
  puts("RTC REG 03 = 06");

  puts("RTC SET 02 = 72");  // 12 PM
  check::equal("12 PM", Rtc::now()->hour, 12);
  puts("RTC SET 02 = 61");
  check::equal("1 PM", Rtc::now()->hour, 13);
  puts("RTC SET 02 = 52");
  check::equal("12 AM", Rtc::now()->hour, 0);
  puts("RTC SET 02 = 51");
  check::equal("11 AM", Rtc::now()->hour, 11);

  puts("RTC SET 11 = 19 40");
  check::equal("temperature", *Rtc::temperature(), 101);  // 25.25
  puts("RTC SET 11 = F5 C0");
  check::equal("negative temperature", *Rtc::temperature() == -41, true);  // -10.25

  // Alarms
  check::equal("daily alarm", Rtc::set({2028, 2, 28, 6, 29, 59}) == twi::Result::Ok &&
               Rtc::set_alarm<Every::Day>(6, 30) == twi::Result::Ok, true);
  puts("RTC REG 07 = 00 30 06 81");
  puts("RTC REG 0E = 05");
  check::equal("no alarm yet", Interrupt::PIN && !Rtc::is_alarm(), true);
  wait(12);
  check::equal("alarm", !Interrupt::PIN && Rtc::is_alarm(), true);
  wait(10);
  check::equal("still low", Interrupt::PIN, false);
  check::equal("clear", Rtc::clear_alarm() == twi::Result::Ok, true);
  check::equal("high again", Interrupt::PIN && !Rtc::is_alarm(), true);
  wait(12);
  check::equal("only once", Interrupt::PIN, true);

  check::equal("minute alarm", Rtc::set_alarm<Every::Minute>(0, 0, 12) == twi::Result::Ok, true);
  puts("RTC REG 07 = 12 80 80 81");
  check::equal("hour alarm", Rtc::set_alarm<Every::Hour>(0, 34, 12) == twi::Result::Ok, true);
  puts("RTC REG 07 = 12 34 80 81");
  check::equal("alarm every second", Rtc::set_alarm<Every::Second>() == twi::Result::Ok, true);
  puts("RTC REG 07 = 80 80 80 81");
  wait(12);
  check::equal("first", Interrupt::PIN, false);
  puts("RTC SET 0F = 03");  // alarm 2 is not ours
  check::equal("clear", Rtc::clear_alarm() == twi::Result::Ok, true);
  puts("RTC REG 0F = 02");
  wait(12);
  check::equal("second", Interrupt::PIN, false);
  check::equal("turn off", Rtc::turn_off_output() == twi::Result::Ok, true);
  puts("RTC REG 0E = 04");
  check::equal("released", Interrupt::PIN, true);
  check::equal("square wave", Rtc::start_square_wave(Frequency::Hz4096) == twi::Result::Ok, true);
  puts("RTC REG 0E = 10");

  puts("RTC GONE");
  check::equal("nack", Rtc::set({}) == twi::Result::Nack, true);
  check::equal("nothing", Rtc::now().has_value(), false);
  check::end();
}
