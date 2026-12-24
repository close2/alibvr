// EXPECT: Set all pins of the display
#include "lcd.h"
int main() {
  alibvr::lcd::Lcd<{.d7 = PIN_C3(), .d6 = PIN_C2(), .d5 = PIN_C1(), .d4 = PIN_C0(), .enable = PIN_C4()}>::init();
}
