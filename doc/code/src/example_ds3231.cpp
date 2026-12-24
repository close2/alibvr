#include <util/delay.h>
#include "ds3231.h"
#include "uart.h"

// [ds3231_ex]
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
// [ds3231_ex]
