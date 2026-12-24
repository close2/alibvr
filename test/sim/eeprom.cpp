#include "check.h"
#include "eeprom.h"

using namespace alibvr;

struct Settings {
  uint8_t brightness;
  int16_t offset;
  bool operator==(const Settings&) const = default;
};
typedef eeprom::Variable<Settings, 10> A;
typedef eeprom::Variable<uint32_t, A::end> B;
typedef eeprom::Variable<Settings, 10, 1> NewVersion;
static_assert(A::end == 15 && B::address == 15 && B::end == 21);
static_assert(eeprom::Variable<uint8_t, E2END - 2>::end == E2END + 1);
// The usual test for this crc: "123456789" is 0x29B1 if it starts with 0xFFFF.
static_assert([] {
  uint16_t crc = 0xFFFF;
  for (char c = '1'; c <= '9'; c++) crc = eeprom::_crc(crc, c);
  return crc;
}() == 0x29B1);

int main() {
  check::begin();
  check::equal("empty", A::load().has_value(), false);
  check::equal("default", B::load().value_or(77), 77);
  A::save({.brightness = 3, .offset = -5});
  B::save(0x12345678);
  check::equal("struct", A::load() == Settings{3, -5}, true);
  check::equal("number", B::load().value_or(0), 0x12345678);
  check::equal("another version", NewVersion::load().has_value(), false);
  A::save({4, 1000});
  check::equal("changed", A::load() == Settings{4, 1000}, true);
  check::equal("the other one is unchanged", B::load().value_or(0), 0x12345678);
  eeprom_write_byte(reinterpret_cast<uint8_t*>(11), 1);
  check::equal("damaged", A::load().has_value(), false);
  B::erase();
  check::equal("erased", B::load().has_value(), false);
  B::erase();
  check::equal("erased twice", B::load().has_value(), false);
  B::save(5);
  check::equal("saved again", B::load().value_or(0), 5);
  puts("EEPROM F = 05 00 00 00");
  check::equal("before the first", eeprom_read_byte(reinterpret_cast<uint8_t*>(9)), 0xFF);
  check::equal("after the last", eeprom_read_byte(reinterpret_cast<uint8_t*>(21)), 0xFF);
  check::end();
}
