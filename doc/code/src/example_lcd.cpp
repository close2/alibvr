#define F_CPU 8000000

#include "lcd.h"
#include "tasks.h"

// [lcd_ex]
using namespace alibvr;

typedef lcd::Lcd<
  lcd::Config{.columns = 16, .rows = 2},
  lcd::DataPins<PIN_C3, PIN_C2, PIN_C1, PIN_C0>,  // D7, D6, D5, D4
  PIN_C4,                                         // E
  PIN_C5                                          // RS
> Display;

uint32_t show_seconds(uint32_t) {
  static uint16_t seconds = 0;
  Display::move_to(0, 1);
  Display::print(seconds++, " s"_flash);
  return clock::ms_to_units<1000>();
}
ALIBVR_TASK(show_seconds);

int main() {
  Display::init();
  Display::print("Hello"_flash);
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [lcd_ex]
