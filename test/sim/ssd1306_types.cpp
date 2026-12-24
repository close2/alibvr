// DEVICES: ssd1306
// The other types of displays.
#include "check.h"
#include "ssd1306.h"

using namespace alibvr;
using namespace alibvr::ssd1306;

typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef Display<Bus, {.height = 32, .address = 0x3D}> Small;
typedef Display<Bus, {.height = 32, .address = 0x3D, .upside_down = true}> Turned;

int main() {
  check::begin();
  Bus::init();
  puts("OLED 3D 32");
  check::equal("init", Small::init() == twi::Result::Ok, true);
  puts("OLED STATE 1");
  Small::move_to(0, 4);
  Small::print("no");
  puts("OLED LIT 0");
  Small::move_to(0, 3);
  Small::print("L");
  puts("OLED PIXEL 0 24 1");
  puts("OLED PIXEL 4 24 0");
  puts("OLED PIXEL 4 30 1");
  puts("OLED LIT 11");

  check::equal("upside down", Turned::init() == twi::Result::Ok, true);
  Turned::print("L");
  puts("OLED STATE 1");
  puts("OLED PIXEL 127 31 1");
  puts("OLED PIXEL 123 31 0");
  puts("OLED PIXEL 123 25 1");
  puts("OLED LIT 11");
  check::end();
}
