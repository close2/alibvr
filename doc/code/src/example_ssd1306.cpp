#define F_CPU 8000000

#include "ssd1306.h"

// [ssd1306_ex]
using namespace alibvr;

typedef twi::Master<{.frequency = 400000}> Bus;
typedef ssd1306::Display<Bus> Oled;

int main() {
  Bus::init();
  if (Oled::init() != twi::Result::Ok) for (;;);  // no display
  Oled::print("Hello\nWorld");
  Oled::move_to(0, 3);  // column, row
  Oled::print_big(21, " °C");
  for (;;);
}
// [ssd1306_ex]
