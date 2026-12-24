#include "check.h"
#include "ssd1306.h"

using namespace alibvr;
using namespace alibvr::ssd1306;

constexpr auto small = image("#.",
                             " #");
static_assert(small.bytes[0][0] == 0b01 && small.bytes[0][1] == 0b10);
constexpr auto high = image("#", "#", "#", "#", "#", "#", "#", "#", ".", "#");
static_assert(sizeof(high.bytes) == 2 && high.bytes[0][0] == 0xFF && high.bytes[1][0] == 0b10);

typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef Display<Bus> Oled;
typedef Display<Bus, {.address = 0x3D}> Nobody;
static_assert(Oled::columns == 21 && Oled::rows == 8);
static_assert(Display<Bus, {.height = 32}>::rows == 4);

constexpr auto heart PROGMEM = image(
  " ## ## ",
  "#######",
  "#######",
  " ##### ",
  "  ###  ",
  "   #   ",
  "       ",
  "       ",
  "#.....#");

constexpr auto wide PROGMEM = [] {
  Image<20, 8> result;
  for (uint8_t i = 0; i < 20; i++) result.bytes[0][i] = i + 1;
  return result;
}();

int main() {
  check::begin();
  Bus::init();
  check::equal("no display", Oled::init() == twi::Result::NoDevice, true);
  puts("OLED 3C 64");
  check::equal("wrong address", Nobody::init() == twi::Result::NoDevice, true);
  check::equal("init", Oled::init() == twi::Result::Ok, true);
  puts("OLED STATE 1");
  puts("OLED LIT 0");
  Oled::print("Hi");
  puts("OLED RAM 0 0 = 7F 08 08 08 7F 00 00 44 7D 40 00 00");
  puts("OLED PIXEL 0 0 1");
  puts("OLED PIXEL 1 0 0");
  puts("OLED PIXEL 0 6 1");
  puts("OLED PIXEL 0 7 0");
  puts("OLED PIXEL 4 6 1");

  // The next line, numbers and special characters
  Oled::move_to(20, 2);
  Oled::print("1.2\n", uint8_t(7), "°"_flash);  // "." doesn't fit into the row
  puts("OLED RAM 2 78 = 00 42 7F 40 00 00 00 00");
  puts("OLED RAM 2 0 = 00 00 00 00 00 00");
  puts("OLED RAM 3 0 = 01 71 09 05 03 00 00 06 09 09 06 00 00");

  Oled::move_to(1, 3);
  Oled::clear_rest();
  puts("OLED RAM 3 0 = 01 71 09 05 03 00 00 00 00 00 00 00 00");
  Oled::print("i");
  puts("OLED RAM 3 6 = 00 44 7D 40 00 00 00 00");

  // The last row
  Oled::move_to(0, 7);
  Oled::print("!\n!\n!");
  puts("OLED RAM 7 0 = 00 00 5F 00 00 00 00 00");
  puts("OLED RAM 0 0 = 7F 08 08 08 7F 00 00 44 7D 40 00 00");
  Oled::move_to(200, 200);
  Oled::print("!");
  Oled::clear_rest();

  Oled::clear();
  puts("OLED LIT 0");
  Oled::print_big("L");
  puts("OLED LIT 44");
  puts("OLED RAM 0 0 = FF FF 00 00 00");
  puts("OLED RAM 1 0 = 3F 3F 30 30 30 30 30 30 30 30 00 00 00");
  Oled::print("L");  // continues at the top
  puts("OLED RAM 0 C = 7F 40 40 40 40 00 00");
  Oled::print_big("\n-");
  puts("OLED RAM 2 0 = C0 C0 C0 C0 C0 C0 C0 C0 C0 C0 00 00");
  puts("OLED RAM 3 0 = 00 00 00");
  Oled::move_to(0, 7);
  Oled::print_big("L");  // Only the upper half
  puts("OLED RAM 7 0 = FF FF 00 00");
  puts("OLED RAM 0 0 = FF FF 00 00 00");

  Oled::clear();
  Oled::draw(100, 2, heart);
  puts("OLED LIT 29");
  puts("OLED RAM 2 63 = 00 06 0F 1F 3E 1F 0F 06 00");
  puts("OLED RAM 3 63 = 00 01 00 00 00 00 00 01 00");
  Oled::draw(125, 7, wide);
  puts("OLED RAM 7 7C = 00 01 02 03");
  puts("OLED RAM 7 0 = 00 00");
  Oled::draw(0, 7, wide);
  puts("OLED RAM 7 0 = 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F 10 11 12 13 14 00");
  Oled::draw(0, 8, wide);
  Oled::draw(128, 0, wide);
  puts("OLED RAM 0 0 = 00 00");

  Oled::clear();
  for (uint16_t i = 0; i < 256; i++) Oled::print('\n');
  Oled::print("!");  // must not start again at the top
  puts("OLED LIT 0");

  Oled::clear();
  Oled::set_inverted(true);
  puts("OLED LIT 8192");
  Oled::set_inverted(false);
  Oled::turn_off();
  puts("OLED STATE 0");
  Oled::turn_on();
  Oled::set_contrast(255);
  puts("OLED LIT 0");

  // All characters.  "OLED SHOW" prints them.
  for (uint8_t c = ' '; c <= '~'; c++) {
    if ((c - ' ') % 21 == 0) Oled::move_to(0, (c - ' ') / 21);
    Oled::print(char(c));
  }
  Oled::print("\n°µäöüÄÖÜß\x7F");
  puts("OLED RAM 4 3C = 08 04 08 10 08 00 00");
  puts("OLED RAM 5 30 = 7E 01 49 4E 30 00 02 01 51 09 06 00 00");
#ifdef SHOW
  puts("OLED SHOW");
#endif
  check::end();
}
