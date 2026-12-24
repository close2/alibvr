#define F_CPU 8000000

#include "irqs.h"
#include "ports.h"

typedef PIN_C2 Led;
typedef PIN_D2 Button;  // The pin of INT0

// [irq_task]
void toggleLed() {
  Led::toggle();
}
ALIBVR_IRQ_TASK(INT0, toggleLed);
// [irq_task]

int main() {
  Led::DDR = alibvr::ports::DataDirection::Output;
  Button::setToInput(alibvr::ports::PullUp::On);

  EICRA = _BV(ISC01);  // when the button connects the pin to ground
  EIMSK = _BV(INT0);
  sei();

  for (;;);
}

ALIBVR_IRQS();
