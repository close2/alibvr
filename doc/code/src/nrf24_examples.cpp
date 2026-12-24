#define F_CPU 8000000

#include "nrf24.h"
#include "pin_irqs.h"

#include <avr/sleep.h>

using namespace alibvr;

// [nrf24_addresses]
typedef nrf24::Radio<{
  .ce = PIN_B0(),
  .select = PIN_B1(),
  .irq = PIN_D2(),
  .address = 0xA0B0C0D001,
  .more_addresses = {0x02, 0x03}  // 0xA0B0C0D002 and 0xA0B0C0D003
}> Radio;

void toggle_leds() {
  uint8_t bytes[32];
  while (const auto packet = Radio::receive(bytes)) {
    // packet->size is the number of bytes
    if (packet->pipe == 1) PIN_C0::toggle();
    if (packet->pipe == 2) PIN_C1::toggle();
    if (packet->pipe == 3) PIN_C2::toggle();
  }
}
// [nrf24_addresses]

// [nrf24_sleep]
// The irq pin of the radio is low as long as there is a new packet.
void wake_up();
typedef pin_irqs::External<PIN_D2, pin_irqs::Edge::Low, wake_up> RadioIrq;
ALIBVR_PIN_IRQ(RadioIrq);
void wake_up() {
  RadioIrq::disable();
  sleep_disable();  // If the packet is faster than sleep_cpu(), don't sleep at all.
}

void sleep_until_packet() {
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  sleep_enable();
  RadioIrq::enable();
  sleep_cpu();
}
// [nrf24_sleep]

// [nrf24_fixed]
// Many old programs use packets with a fixed size.
typedef nrf24::Radio<{
  .ce = PIN_B0(),
  .select = PIN_B1(),
  .data_rate = nrf24::DataRate::Kbit250,  // The longest range
  .payload_size = 8
}> Transmitter;
// [nrf24_fixed]

int main() {
  Transmitter::init();
  if (Transmitter::send(0xA0B0C0D001, uint32_t(1)) != nrf24::Result::Ok) Transmitter::turn_off();
  Radio::init();
  Radio::listen();
  for (;;) {
    sleep_until_packet();
    toggle_leds();
  }
}
ALIBVR_IRQS();
