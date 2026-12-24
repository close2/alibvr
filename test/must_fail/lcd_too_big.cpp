// EXPECT: up to 80 characters
#include "lcd.h"
using namespace alibvr::lcd;
int main() {
  Lcd<Config{.columns = 40, .rows = 4}, DataPins<PIN_C3, PIN_C2, PIN_C1, PIN_C0>, PIN_C4, PIN_C5>::init();
}
