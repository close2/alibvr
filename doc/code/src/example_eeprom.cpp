#define F_CPU 8000000

#include "eeprom.h"

// [eeprom_ex]
using namespace alibvr;

struct Settings {
  uint8_t brightness = 100;
  uint16_t delay_ms = 500;
};
typedef eeprom::Variable<Settings> Stored;

int main() {
  Settings settings = Stored::load().value_or(Settings{});
  settings.brightness += 10;
  Stored::save(settings);
}
// [eeprom_ex]
