#define F_CPU 8000000

#include "pulse_uart.h"

// [pulse_uart_ex]
using namespace alibvr;

typedef PIN_C1 Led;

typedef pulse_uart::Tx<PIN_D4, pulse_uart::TxConfig{.zero_us = 1000}> Transmitter;
typedef pulse_uart::Rx<PIN_D3, pulse_uart::RxConfig{.zero_us = 1000, .rx_buffer = 8}> Receiver;
ALIBVR_PULSE_UART(Receiver);

int main() {
  Led::DDR = ports::DataDirection::Output;
  Transmitter::init();
  Receiver::init();
  for (;;) {
    Transmitter::write('x');
    if (const auto c = Receiver::read()) {
      if (*c == 'x') Led::toggle();
    }
  }
}
ALIBVR_IRQS();
// [pulse_uart_ex]
