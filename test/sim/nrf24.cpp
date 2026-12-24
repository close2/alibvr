#include "check.h"
#include "nrf24.h"

using namespace alibvr;
using namespace alibvr::nrf24;

typedef Radio<{
  .ce = PIN_C0(), .select = PIN_B1(), .irq = PIN_C1(),
  .address = 0xA1A2A3A4A5, .more_addresses = {0x11, 0, 0x33},
  .channel = 0x4C
}> Dynamic;

typedef Radio<{
  .ce = PIN_C0(), .select = PIN_B1(),
  .address = 0xB1B2B3, .address_width = 3,
  .channel = 2, .data_rate = DataRate::Kbit250, .payload_size = 4,
  .power = Power::Minus12, .retries = 3, .retry_delay_us = 750
}> Fixed;

typedef Radio<{
  .ce = PIN_C0(), .select = PIN_B1(),
  .data_rate = DataRate::Mbit2, .payload_size = 32, .auto_ack = false, .spi_frequency = F_CPU / 20
}> OnlySend;

struct Measurement {
  uint8_t sensor;
  int16_t value;
};
static_assert(sizeof(Measurement) == 3);

template <uint32_t us>
void wait() { __builtin_avr_delay_cycles(us * (F_CPU / 1000000)); }

int main() {
  check::begin();
  puts("NRF24 C0 B1 C1");
  Dynamic::init();
  puts("RADIO STATE standby");
  check::equal("connected", Dynamic::is_connected(), true);
  puts("RADIO REGISTER 00 3E");
  puts("RADIO REGISTER 03 3");
  puts("RADIO REGISTER 04 5F");
  puts("RADIO REGISTER 06 06");  // 1 Mbit/s, 0 dBm
  puts("RADIO REGISTER 1D 4");

  // Send
  const uint8_t bytes[] = {1, 2, 3, 4, 5};
  puts("RADIO ANSWER 0");
  check::equal("send", Dynamic::send(0xE1E2E3E4E5, bytes) == Result::Ok, true);
  puts("RADIO SENT E1E2E3E4E5 1 = 1 2 3 4 5");
  puts("RADIO STATE standby");
  puts("RADIO ANSWER F");
  check::equal("last try", Dynamic::send(0xE1E2E3E4E6, Measurement{7, 0x1234}) == Result::Ok, true);
  puts("RADIO SENT E1E2E3E4E6 10 = 7 34 12");
  puts("RADIO SILENT");
  uint8_t many[33] = {9};
  check::equal("no ack", Dynamic::send(0xE1E2E3E4E5, std::span(many).first(32)) == Result::NoAck, true);
  puts("RADIO REGISTER 07 0E");
  puts("RADIO ANSWER 1");
  check::equal("after no ack", Dynamic::send(0xE1E2E3E4E5, uint8_t(0x42)) == Result::Ok, true);
  puts("RADIO SENT E1E2E3E4E5 2 = 42");
  check::equal("too long", Dynamic::send(0xE1E2E3E4E5, many) == Result::WrongSize, true);
  check::equal("empty", Dynamic::send(0xE1E2E3E4E5, std::span<const uint8_t>()) == Result::WrongSize, true);

  // Receive
  puts("RADIO LOST A1A2A3A4A5 = 1");
  Dynamic::listen();
  puts("RADIO STATE rx");
  check::equal("nothing", Dynamic::is_available() || Dynamic::receive(many), false);
  puts("RADIO PACKET A1A2A3A4A5 = 5 6");
  check::equal("available", Dynamic::is_available(), true);
  auto packet = Dynamic::receive(many);
  check::equal("receive", packet && packet->size == 2 && packet->pipe == 1 && many[0] == 5 && many[1] == 6, true);
  check::equal("only once", Dynamic::is_available() || Dynamic::receive(many), false);

  puts("RADIO PACKET A1A2A3A411 = 1");
  puts("RADIO PACKET A1A2A3A433 = 2 3");
  puts("RADIO PACKET A1A2A3A4A5 = 7 34 12");
  puts("RADIO LOST A1A2A3A4A5 = 4");
  packet = Dynamic::receive(many);
  check::equal("address 2", packet && packet->size == 1 && packet->pipe == 2 && many[0] == 1, true);
  packet = Dynamic::receive(std::span(many).first(1));
  check::equal("short buffer", packet && packet->size == 2 && packet->pipe == 4 && many[0] == 2 && many[1] == 6, true);
  const auto m = Dynamic::receive<Measurement>();
  check::equal("struct", m && m->sensor == 7 && m->value == 0x1234, true);
  check::equal("empty again", Dynamic::is_available(), false);
  puts("RADIO PACKET A1A2A3A4A5 = 1 2");
  check::equal("wrong size", Dynamic::receive<Measurement>().has_value(), false);
  puts("RADIO LOST A1A2A3A400 = 1");  // The second address isn't used
  puts("RADIO PACKET A1A2A3A4A5 = 1 2");
  puts("RADIO BROKEN");
  check::equal("broken", Dynamic::receive(many).has_value(), false);
  check::equal("broken packet is removed", Dynamic::is_available(), false);

  // Send while listening.  Received packets aren't lost.
  puts("RADIO PACKET A1A2A3A4A5 = 77");
  puts("RADIO ANSWER 0");
  check::equal("send while listening", Dynamic::send(0xE1E2E3E4E5, bytes) == Result::Ok, true);
  puts("RADIO STATE rx");
  puts("RADIO LOST E1E2E3E4E5 = 1");  // This isn't our address
  check::equal("still there", Dynamic::receive<uint8_t>().value_or(0), 0x77);
  Dynamic::turn_off();
  puts("RADIO STATE off");
  Dynamic::turn_on();
  puts("RADIO STATE rx");  // It continues to listen
  puts("RADIO PACKET A1A2A3A4A5 = 78");
  check::equal("receive after turn on", Dynamic::receive<uint8_t>().value_or(0), 0x78);
  Dynamic::stop_listening();
  puts("RADIO STATE standby");
  Dynamic::turn_off();
  puts("RADIO STATE off");
  Dynamic::turn_on();
  check::equal("send after turn on", Dynamic::send(0xE1E2E3E4E5, bytes) == Result::Ok, true);

  // Fixed size, other settings, polling
  Fixed::init();
  puts("RADIO REGISTER 03 1");
  puts("RADIO REGISTER 04 23");
  puts("RADIO REGISTER 06 22");  // 250 kbit/s, -12 dBm
  puts("RADIO REGISTER 1C 0");
  puts("RADIO ANSWER 3");
  check::equal("0s are added", Fixed::send(0xD1D2D3, Measurement{1, 2}) == Result::Ok, true);
  puts("RADIO SENT D1D2D3 4 = 1 2 0 0");
  puts("RADIO ANSWER 4");
  check::equal("too many losses", Fixed::send(0xD1D2D3, bytes) == Result::WrongSize &&
               Fixed::send(0xD1D2D3, uint32_t(5)) == Result::NoAck, true);
  Fixed::listen();
  puts("RADIO LOST B1B2B3 = 1 2 3");
  puts("RADIO PACKET B1B2B3 = 1 2 3 4");
  puts("RADIO PACKET B1B2B3 = 9 0 0 0");
  check::equal("fixed", Fixed::receive<uint32_t>().value_or(0), 0x04030201);
  check::equal("fixed, smaller type", Fixed::receive<Measurement>().value_or(Measurement{}).sensor, 9);
  check::equal("fixed, empty", Fixed::receive<uint32_t>().has_value(), false);

  OnlySend::init();
  puts("RADIO REGISTER 01 0");
  puts("RADIO REGISTER 06 0E");  // 2 Mbit/s
  puts("RADIO SILENT");
  check::equal("without ack", OnlySend::send(0xE1E2E3E4E5, uint8_t(1)) == Result::Ok, true);

  // Other hardware
  puts("RADIO OLD");
  Dynamic::init();
  puts("RADIO REGISTER 1D 4");
  puts("RADIO REGISTER 1C 3F");
  puts("RADIO SHORT 1");
  check::equal("short: connected", Dynamic::is_connected(), false);
  check::equal("short: send", Dynamic::send(0xE1E2E3E4E5, bytes) == Result::Timeout, true);
  check::equal("short: receive", Fixed::receive<uint32_t>().has_value(), false);
  puts("RADIO DISCONNECTED");
  check::equal("no radio: connected", Dynamic::is_connected(), false);
  check::equal("no radio: send", Dynamic::send(0xE1E2E3E4E5, bytes) == Result::Timeout, true);
  check::equal("no radio: receive", Fixed::receive<uint32_t>().has_value(), false);
  check::end();
}
