#include "check.h"
#include "pulse_uart.h"

using namespace alibvr;
using namespace alibvr::pulse_uart;

constexpr uint16_t zero_us = 1000;
typedef Tx<PIN_B1, TxConfig{.zero_us = zero_us}> Transmitter;
typedef Rx<PIN_D3, RxConfig{.zero_us = zero_us, .rx_buffer = 8}> Receiver;
ALIBVR_PULSE_UART(Receiver);

volatile uint8_t last;
typedef Tx<PIN_B2, TxConfig{.zero_us = zero_us, .inverted = true}> InvertedTransmitter;
typedef Rx<PIN_D4, RxConfig{.zero_us = zero_us, .inverted = true, .rx_task = [](uint8_t c) { last = c; }}> InvertedReceiver;
ALIBVR_PULSE_UART(InvertedReceiver);

int main() {
  check::begin();
  puts("WIRE B1 D3");
  puts("WIRE B2 D4");
  Transmitter::init();
  Receiver::init();
  check::equal("nothing", Receiver::read().has_value(), false);
  Transmitter::write(0x35);
  puts("HIGH B1 500");
  puts("PERIOD B1 1000");  // The last bit is 0
  Transmitter::write(0x80);
  puts("PERIOD B1 1500");
  Transmitter::print("ab");
  check::equal("byte", Receiver::read().value_or(0), 0x35);
  check::equal("1 is the last bit", Receiver::read().value_or(0), 0x80);
  check::equal("text", Receiver::read() == uint8_t('a') && Receiver::read() == uint8_t('b'), true);
  check::equal("empty", Receiver::read().has_value(), false);

  // Noise is ignored
  for (uint8_t i = 0; i < 30; i++) PIN_B1::toggle();
  Transmitter::write(0xFF);
  check::equal("after noise", Receiver::read().value_or(0), 0xFF);
  check::equal("nothing else", Receiver::read().has_value(), false);

  InvertedTransmitter::init();
  InvertedReceiver::init();
  InvertedTransmitter::write(0xA5);
  check::equal("inverted", last, 0xA5);
  check::equal("low if idle", PIN_B2::PORT, false);
  check::equal("the other one", Receiver::read().has_value(), false);
  check::end();
}
ALIBVR_IRQS();
