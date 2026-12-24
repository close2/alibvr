#include "check.h"
#include "lcd.h"

// The simulator contains a display with 4 * 20 characters, which is connected
// to those pins.
using namespace alibvr;
typedef lcd::Lcd<{.columns = 20, .rows = 4,
                  .d7 = PIN_C3(), .d6 = PIN_C2(), .d5 = PIN_C1(), .d4 = PIN_C0(),
                  .enable = PIN_C4(), .register_select = PIN_C5()}> Lcd;

int main() {
  check::begin();
  Lcd::init();
  Lcd::print("Hello "_flash, 42, " 0x", text::Hex(uint8_t(171)));
  puts("LCD 0 Hello 42 0xAB  ");
  Lcd::move_to(0, 1);
  Lcd::print("second");
  Lcd::move_to(2, 2);
  Lcd::print("third");
  Lcd::move_to(0, 3);
  Lcd::print("fourth");
  puts("LCD 0 Hello 42 0xAB         third");
  puts("LCD 1 second        ");
  puts("LCD 2   third       ");
  puts("LCD 3 fourth");
  Lcd::clear();
  Lcd::move_to(0, 0);  // only necessary in the simulator
  Lcd::print('x');
  puts("LCD 0 x                             ");
  puts("LCD 1       ");
  check::end();
}
