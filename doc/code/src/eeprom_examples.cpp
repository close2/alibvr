#define F_CPU 8000000

#include "eeprom.h"

using namespace alibvr;

// [eeprom_more]
struct Settings {
  uint8_t brightness;
  uint16_t delay_ms;
};
typedef eeprom::Variable<Settings, 0, 2> Stored;  // Version 2 of this struct
typedef eeprom::Variable<uint32_t, Stored::end> OperatingHours;

void one_hour_has_passed() {
  OperatingHours::save(OperatingHours::load().value_or(0) + 1);
}
// [eeprom_more]

int main() {
  Stored::save({.brightness = 3, .delay_ms = 100});
  one_hour_has_passed();
}
