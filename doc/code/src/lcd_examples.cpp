#define F_CPU 8000000

#include "lcd.h"

using namespace alibvr;

typedef lcd::Lcd<lcd::Config{}, lcd::DataPins<PIN_D7, PIN_D6, PIN_D5, PIN_D4>, PIN_B0, PIN_B1> Display;

// [lcd_character]
void show_temperature(int8_t celsius) {
  static constexpr uint8_t thermometer[8] = {
    0b00100,
    0b01010,
    0b01010,
    0b01110,
    0b11111,
    0b11111,
    0b01110,
    0b00000
  };
  Display::define_character(1, thermometer);
  Display::move_to(0, 0);
  Display::print(char(1), ' ', celsius, "\xDF" "C"_flash);  // DF is the degree sign
}
// [lcd_character]

int main() {
  Display::init();
  show_temperature(21);
}
