#define F_CPU 8000000

#include "tasks.h"
#include "ports.h"

typedef PIN_C1 Led1;
typedef PIN_C3 LedButton;
typedef PIN_B1 Button;

void initPorts() {
  Led1::DDR = alibvr::ports::DataDirection::Out;
  LedButton::DDR = alibvr::ports::DataDirection::Out;
  Button::DDR = alibvr::ports::DataDirection::Input;
}

// [task_ex]
uint16_t toggleLed1(uint16_t) {
  Led1::toggle();
  return alibvr::clock::ms_to_units<300>();
}
ALIBVR_TASK(toggleLed1);

// Instead of fetching the current input from a pin,
// an irq-task could set a flag.  The current code
// would toggle continuously while the button is pressed.
void toggleLedButton(uint32_t) {
  if (Button::PIN) {
    LedButton::toggle();
  }
}
ALIBVR_TASK(toggleLedButton);

int main(void) {
  initPorts();
  for(;;) {
    ALIBVR_EXEC_TASKS();
  }
}
ALIBVR_IRQS();
// [task_ex]

