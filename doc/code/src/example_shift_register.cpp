#define F_CPU 8000000

#include "shift_register.h"

#include <util/delay.h>

// [shift_register_ex]
using namespace alibvr;

// 16 outputs
typedef shift_register::Outputs<{.latch = PIN_B1(), .count = 2}> Outputs;
typedef Outputs::Pin<0> Led;     // QA of the first chip
typedef Outputs::Pin<15> Relay;  // QH of the second chip

int main() {
  Outputs::init();
  Relay::PORT = 1;
  for (;;) {
    Led::toggle();
    _delay_ms(500);
  }
}
// [shift_register_ex]
