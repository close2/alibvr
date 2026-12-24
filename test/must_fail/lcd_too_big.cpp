// EXPECT: up to 80 characters
#include "lcd.h"
using namespace alibvr::lcd;
int main() {
  Lcd<{.columns = 40, .rows = 4,
       .d7 = PIN_C3(), .d6 = PIN_C2(), .d5 = PIN_C1(), .d4 = PIN_C0(),
       .enable = PIN_C4(), .register_select = PIN_C5()}>::init();
}
