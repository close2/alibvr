#define F_CPU 8000000

#include "lcd.h"
#include "tasks.h"

// [lcd_ex]
using namespace alibvr;

typedef lcd::Lcd<{
  .columns = 16,
  .rows = 2,
  .d7 = PIN_C3(),
  .d6 = PIN_C2(),
  .d5 = PIN_C1(),
  .d4 = PIN_C0(),
  .enable = PIN_C4(),
  .register_select = PIN_C5()
}> Display;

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
