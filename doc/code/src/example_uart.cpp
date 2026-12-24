#define F_CPU 8000000

#include "uart.h"

// [uart_ex]
using namespace alibvr::uart;

typedef Uart<Config{.baud = 9600, .tx_buffer = 32, .rx_buffer = 16}> Serial;
ALIBVR_UART(Serial);

int main() {
  Serial::init();
  Serial::print("Type something!\r\n"_flash);
  for (;;) {
    if (const auto c = Serial::read()) {
      Serial::print("You have typed ", char(*c), ", which is ", *c, "\r\n");
    }
  }
}
ALIBVR_IRQS();
// [uart_ex]
