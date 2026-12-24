#define F_CPU 8000000

#include "clock.h"
#include "ssd1306.h"

using namespace alibvr;

typedef twi::Master<{.frequency = 400000}> Bus;

// [ssd1306_small]
typedef ssd1306::Display<Bus, {.height = 32}> Small;  // 0.91"
// [ssd1306_small]
// [ssd1306_sh1106]
typedef ssd1306::Display<Bus, {.controller = ssd1306::Controller::SH1106}> Big;  // 1.3"
// [ssd1306_sh1106]
typedef ssd1306::Display<Bus> Oled;

// [ssd1306_draw]
constexpr auto heart PROGMEM = ssd1306::image(
  " ## ## ",
  "#######",
  "#######",
  " ##### ",
  "  ###  ",
  "   #   ");

void show_heart() {
  Oled::draw(60, 4, heart);  // x in pixels, row
}
// [ssd1306_draw]

// [ssd1306_rest]
void show(uint16_t value) {
  Oled::move_to(0, 0);
  Oled::print("Value: ", value);
  Oled::clear_rest();  // The previous number might have been longer.
}
// [ssd1306_rest]

int main() {
  Bus::init();
  if (Small::init() != twi::Result::Ok) return 1;
  if (Big::init() != twi::Result::Ok) return 1;
  if (Oled::init() != twi::Result::Ok) return 1;
  show_heart();
  for (;;) show(clock::now<uint16_t>());
}
ALIBVR_IRQS();
