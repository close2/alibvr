#define F_CPU 8000000

#include "max7219.h"

#include <util/delay.h>

// [max7219_ex]
using namespace alibvr;

typedef max7219::Digits<{.select = PIN_B2()}> Display;

int main() {
  Display::init();
  Display::print("t "_flash);
  for (int16_t temperature = -55;; temperature++) {
    // -5.5 at the right side
    Display::print_number<{.first = 2, .width = 6, .decimals = 1}>(temperature);
    _delay_ms(100);
  }
}
// [max7219_ex]
