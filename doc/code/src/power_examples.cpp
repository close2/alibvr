#define F_CPU 8000000

#include "pin_irqs.h"
#include "power.h"
#include "uart.h"

using namespace alibvr;

typedef uart::Uart<uart::Config{.tx_buffer = 16}> Serial;
ALIBVR_UART(Serial);

// [power_button]
volatile bool button_pressed = false;
typedef pin_irqs::Change<[] { button_pressed = true; }, PIN_D4> WakeUp;
ALIBVR_PIN_IRQ(WakeUp);

void sleep_until_button_is_pressed() {
  Serial::flush();  // The uart is stopped as well.
  button_pressed = false;
  WakeUp::enable();
  power::power_down_until([] { return bool(button_pressed); });
  WakeUp::disable();
}
// [power_button]

int main() {
  PIN_D4::setToInput(ports::PullUp::On);
  Serial::init();
  for (;;) {
    sleep_until_button_is_pressed();
    Serial::print("Good morning\r\n"_flash);
  }
}
ALIBVR_IRQS();
