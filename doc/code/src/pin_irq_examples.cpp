#define F_CPU 8000000

#include "pin_irqs.h"

using namespace alibvr;

// [pin_irq_change]
// The position of a rotary encoder, which is connected to C0 and C1.
volatile int8_t position = 0;

void on_change() {
  static uint8_t previous = 0;
  const uint8_t now = ports::get_pins<ports::IOReg::PINx, PIN_C1, PIN_C0>();
  // The order is 0, 1, 3, 2.  In the other direction 0, 2, 3, 1.
  static constexpr int8_t steps[4][4] = {
    { 0,  1, -1,  0},
    {-1,  0,  0,  1},
    { 1,  0,  0, -1},
    { 0, -1,  1,  0}
  };
  position = position + steps[previous][now];
  previous = now;
}

typedef pin_irqs::Change<on_change, PIN_C0, PIN_C1> Encoder;
ALIBVR_PIN_IRQ(Encoder);
// [pin_irq_change]

int main() {
  PIN_C0::setToInput(ports::PullUp::On);
  PIN_C1::setToInput(ports::PullUp::On);
  Encoder::enable();
  for (;;);
}
ALIBVR_IRQS();
