#define F_CPU 8000000

#include "infrared.h"

using namespace alibvr;

// [infrared_task]
volatile uint8_t brightness = 0;

// Executed in the irq handler
void on_code(infrared::Code code) {
  if (code.address != 0) return;  // another remote control
  if (code.command == 0x18) brightness = brightness + 1;  // also while the button is pressed
  if (code.command == 0x45 && !code.is_repeat) PIN_B5::toggle();
}

typedef infrared::Receiver<PIN_D4, {.task = on_code}> Remote;
ALIBVR_INFRARED(Remote);
// [infrared_task]

// [infrared_send]
typedef infrared::Sender<> Television;  // The led is connected with PIN_OC2B (3)

void louder() {
  Television::send(0x04, 0x02);
  // Behave as if the button was pressed for half a second.
  for (uint8_t i = 0; i < 4; i++) Television::send_repeat();
}
// [infrared_send]

int main() {
  PIN_B5::DDR = ports::DataDirection::Output;
  Remote::init();
  Television::init();
  louder();
  for (;;);
}
ALIBVR_IRQS();
