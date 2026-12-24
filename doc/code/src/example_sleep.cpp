#define F_CPU 8000000

#include "irqs.h"
#include "tasks.h"
#include "ports.h"

typedef PIN_C1 Led;
typedef PIN_C3 LedButton;
typedef PIN_INT0 Button;

// [sleep_ex]
ALIBVR_SLEEP_IF_IDLE();

uint32_t blink(uint32_t) {
  Led::toggle();
  return alibvr::clock::ms_to_units<1000>();
}
ALIBVR_TASK(blink);

// The irq handler wakes the avr, and only remembers what has to be done.
volatile bool button_pressed = false;
ALIBVR_IRQ_TASK(INT0, [] { button_pressed = true; });

// The second half of the irq handler.  void tasks are executed after every
// irq and don't prevent sleeping.
void on_button(uint8_t) {
  if (button_pressed) {
    button_pressed = false;
    LedButton::toggle();
  }
}
ALIBVR_TASK(on_button);
// [sleep_ex]

int main() {
  Led::DDR = alibvr::ports::DataDirection::Output;
  LedButton::DDR = alibvr::ports::DataDirection::Output;
  Button::setToInput(alibvr::ports::PullUp::On);
  EICRA |= _BV(ISC01);  // INT0 on falling edge
  EIMSK |= _BV(INT0);
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
