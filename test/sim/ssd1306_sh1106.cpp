// DEVICES: ssd1306
#include "check.h"
#include "ssd1306.h"

using namespace alibvr;
using namespace alibvr::ssd1306;

typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef Display<Bus, {.controller = Controller::SH1106}> Oled;

int main() {
  check::begin();
  Bus::init();
  puts("OLED 3C 64 SH1106");
  check::equal("init", Oled::init() == twi::Result::Ok, true);
  puts("OLED STATE 1");
  puts("OLED LIT 0");
  Oled::print("L");
  Oled::move_to(20, 7);
  Oled::print("L");
  puts("OLED LIT 22");
  puts("OLED PIXEL 0 0 1");
  puts("OLED PIXEL 4 6 1");
  puts("OLED PIXEL 120 56 1");
  puts("OLED PIXEL 124 62 1");
  check::end();
}
