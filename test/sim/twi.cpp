#include "check.h"
#include "twi.h"

using namespace alibvr;
using namespace alibvr::twi;

// Compile time results
consteval uint32_t frequency(uint32_t wanted) {
  const _BitRate b = _bit_rate(wanted);
  return F_CPU / (16 + 2 * b.twbr * (1 << (2 * b.prescale)));
}
static_assert(!_bit_rate(F_CPU / 16 + 1).is_possible && _bit_rate(F_CPU / 16).twbr == 0);
static_assert(frequency(F_CPU / 100) == F_CPU / 100 && frequency(F_CPU / 101) <= F_CPU / 101);
static_assert(frequency(F_CPU / 2000) <= F_CPU / 2000 && frequency(F_CPU / 2000) > F_CPU / 2020);
static_assert(!_bit_rate(F_CPU / 40000).is_possible);
#if F_CPU == 8000000
static_assert(_bit_rate(100000).twbr == 32 && _bit_rate(400000).twbr == 2);
#endif

typedef Master<{.frequency = F_CPU / 100}> Bus;
// The simulator contains an eeprom with this address
typedef Device<Bus, 0x50> Eeprom;
typedef Device<Bus, 0x50, std::endian::little> LittleEndian;
typedef Device<Bus, 0x51> Nobody;

uint8_t starts, stops, last, reads;
typedef Slave<{
  .address = 0x42,
  .general_call = true,
  .on_start = [](bool is_read) { starts++; reads += is_read; },
  .on_receive = [](uint8_t c) { last = c; },
  .on_request = []() -> uint8_t { return last + 1; },
  .on_stop = [] { stops++; }
}> S;
ALIBVR_TWI_SLAVE(S);

int main() {
  check::begin();
  Bus::init();
  check::equal("is present", Eeprom::is_present(), true);
  check::equal("nobody", Nobody::is_present(), false);
  check::equal("no device: read", Bus::read(0x51, std::span<uint8_t>(&last, 1)) == Result::NoDevice, true);
  check::equal("8 bit address", Bus::write(0xA0, std::span<const uint8_t>(&last, 1)) == Result::NoDevice &&
               Bus::read(0xA0, std::span<uint8_t>(&last, 1)) == Result::NoDevice && !Bus::is_present(0xA0), true);
  check::equal("no device: register", Nobody::read_register(0).has_value(), false);

  check::equal("write", Eeprom::write_register<uint16_t>(0x10, 0x1234) == Result::Ok, true);
  check::equal("read 1 byte", Eeprom::read_register(0x10).value_or(0), 0x12);
  check::equal("read 2 bytes", Eeprom::read_register<uint16_t>(0x10).value_or(0), 0x1234);
  check::equal("little endian", LittleEndian::read_register<uint16_t>(0x10).value_or(0), 0x3412);
  check::equal("write 1 byte", Eeprom::write_register(0x11, 0x99) == Result::Ok, true);
  check::equal("signed", int16_t(Eeprom::read_register<int16_t>(0x11).value_or(0)) == int16_t(0x99FF), true);

  const uint8_t bytes[] = {0x20, 1, 2, 3, 4, 5};
  check::equal("write many", Bus::write(0x50, bytes) == Result::Ok, true);
  uint8_t received[5];
  check::equal("read many", Eeprom::read_registers(0x20, received) == Result::Ok, true);
  check::equal("the same", received[0] == 1 && received[2] == 3 && received[4] == 5, true);
  check::equal("the bus is free", TWCR & (_BV(TWSTO) | _BV(TWSTA)), 0);
  Bus::recover();
  check::equal("after recover", Eeprom::read_register(0x22).value_or(0), 3);

  puts("TWI STUCK 1");
  check::equal("timeout", Bus::write(0x50, bytes) == Result::Timeout, true);
  puts("TWI STUCK 0");
  check::equal("after a timeout", Eeprom::read_register(0x23).value_or(0), 4);

  // The slave, without the hardware.  See the table in the datasheet.
  S::init();
  check::equal("address", TWAR, 0x42 << 1 | 1);
  constexpr uint8_t normal = _BV(TWEN) | _BV(TWIE) | _BV(TWEA);
  check::equal("control", TWCR & normal, normal);
  TWCR = 0;
  bool ok = S::_handle_status(0x60) == normal;
  TWDR = 7;
  ok = ok && S::_handle_status(0x80) == normal && last == 7;
  ok = ok && S::_handle_status(0xA0) == normal;
  check::equal("receive", ok && starts == 1 && stops == 1 && reads == 0, true);
  S::_handle_status(0xA8);
  check::equal("send", TWDR == 8 && reads == 1 && starts == 2, true);
  last = 20;
  S::_handle_status(0xB8);
  check::equal("send more", TWDR, 21);
  S::_handle_status(0xC0);
  check::equal("stop", stops, 2);
  check::equal("bus error", S::_handle_status(0), normal | _BV(TWSTO));
  check::end();
}
ALIBVR_IRQS();
