#define F_CPU 8000000

#include "tasks.h"
#include "ports.h"

typedef PIN_C1 Led;
typedef PIN_C2 Led1;
typedef PIN_C3 Led2;
typedef PIN_C4 LedButton;
typedef PIN_B1 Button;

void initPorts() {
  Led::DDR = alibvr::ports::DataDirection::Out;
  Led1::DDR = alibvr::ports::DataDirection::Out;
  Led2::DDR = alibvr::ports::DataDirection::Out;
  LedButton::DDR = alibvr::ports::DataDirection::Out;
  Button::DDR = alibvr::ports::DataDirection::Input;
}

static volatile uint8_t button_pressed = 0;

// [one_sec_task]
uint32_t toggleLed(uint32_t) {
  Led::toggle();
  return alibvr::clock::ms_to_units<1000>();
}
ALIBVR_TASK(toggleLed);
// [one_sec_task]


uint16_t toggleLed1(uint16_t) {
  Led1::toggle();
  return alibvr::clock::ms_to_units<300>();
}
ALIBVR_TASK(toggleLed1);

// [simple_task]
uint8_t toggleLed2(uint8_t) {
  Led2::toggle();
  return alibvr::clock::us_to_units<700>();
}
ALIBVR_TASK(toggleLed2);
// [simple_task]

// Think of toggleLedButton as the second part of an irq action.
// The irq handler would only set the button_pressed flag.
void toggleLedButton(uint32_t) {
  if (button_pressed) {
    LedButton::toggle();
    button_pressed = 0;
  }
}
ALIBVR_TASK(toggleLedButton);

int main(void) {
  initPorts();
  // [main_loop]
  for(;;) {
    ALIBVR_EXEC_TASKS();
  }
  // [main_loop]
}

// [task_register_irqs]
ALIBVR_IRQS();
// [task_register_irqs]
