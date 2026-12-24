#include "check.h"
#include "ports.h"

// An irq handler and the main program use pins of the same port.
using namespace alibvr;

volatile uint16_t irqs, lost;
bool expected;

ISR(TIMER2_COMPA_vect) {
  if (PIN_B4::PORT != expected || PIN_B4::DDR != ports::DataDirection::Output) lost = lost + 1;
  expected = !expected;
  PIN_B4::PORT = expected;
  irqs = irqs + 1;
  // The next irq occurs at another position of the main loop.
  OCR2A = 40 + (irqs & 31);
}

// The compiler doesn't know the value.
[[gnu::noinline]] void set(bool value) {
  PIN_B1::PORT = value;
  PIN_B2::PORT = !value;
  PIN_B3::DDR = value ? ports::DataDirection::Output : ports::DataDirection::Input;
}

int main() {
  check::begin();
  PIN_B4::DDR = ports::DataDirection::Output;
  TCCR2A = _BV(WGM21);
  OCR2A = 50;
  TCCR2B = _BV(CS21);  // F_CPU / 8
  TIMSK2 = _BV(OCIE2A);
  sei();
  bool is_correct = true;
  for (uint16_t i = 0; i < 30000; i++) {
    set(i & 1);
    if (PIN_B1::PORT != bool(i & 1) || PIN_B2::PORT == bool(i & 1)) is_correct = false;
  }
  TIMSK2 = 0;
  check::equal("many irqs", irqs > 1000, true);
  check::equal("the main program changes its pins", is_correct, true);
  check::equal("the pin of the irq handler is never changed", lost, 0);
  check::end();
}
