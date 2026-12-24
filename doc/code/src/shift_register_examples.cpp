#define F_CPU 8000000

#include "shift_register.h"

using namespace alibvr;

typedef shift_register::Outputs<{
  .latch = PIN_B1(),
  .count = 2,
  .output_enable = PIN_D7()
}> Outputs;

// [shift_register_hold]
void traffic_light(bool go) {
  typedef Outputs::Pin<8> Red;
  typedef Outputs::Pin<10> Green;
  const auto hold = Outputs::hold();
  Red::PORT = !go;
  Green::PORT = go;
}  // Now both change at the same time.
// [shift_register_hold]

// [shift_register_all]
void show_level(uint8_t level) {
  for (uint8_t i = 0; i < 8; i++) Outputs::set(i, i < level);  // sent 8 times
}

void show_level_fast(uint8_t level) {
  Outputs::write<0>((1 << level) - 1);  // all outputs of the first chip
}

void all_off() {
  const uint8_t off[2] = {};
  Outputs::write(off);
}
// [shift_register_all]

int main() {
  Outputs::init();
  for (uint8_t i = 0;; i++) {
    traffic_light(i & 1);
    show_level(i & 7);
    show_level_fast(i & 7);
    all_off();
    if (i == 0) Outputs::turn_off();
    else Outputs::turn_on();
  }
}
