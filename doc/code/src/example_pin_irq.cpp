#define F_CPU 8000000

#include "pin_irqs.h"

// [pin_irq_ex]
using namespace alibvr;
using namespace alibvr::pin_irqs;

volatile uint16_t pulses = 0;
void count() { pulses = pulses + 1; }

typedef External<PIN_INT0, Edge::Rising, count> Counter;
ALIBVR_PIN_IRQ(Counter);

int main() {
  PIN_INT0::setToInput(ports::PullUp::Off);
  Counter::enable();
  for (;;) {
    // ...
  }
}
ALIBVR_IRQS();
// [pin_irq_ex]
