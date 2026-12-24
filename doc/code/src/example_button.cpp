#define F_CPU 8000000

#include "buttons.h"

// [button_ex]
using namespace alibvr;
using namespace alibvr::buttons;

typedef PIN_DIP_28 Led;

// The button connects the pin with GND.
typedef Button<PIN_DIP_4, Config{
  .on_click = [] { Led::toggle(); },
  .on_long_press = [] { Led::PORT = 0; }
}> OnOff;
ALIBVR_BUTTONS(OnOff);

int main() {
  Led::DDR = ports::DataDirection::Output;
  OnOff::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [button_ex]
