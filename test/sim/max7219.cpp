#include "check.h"
#include "max7219.h"

using namespace alibvr;
using namespace alibvr::max7219;

typedef Digits<{.select = PIN_B2(), .count = 2}> D;
typedef Digits<{.select = PIN_B2(), .count = 2, .digits = 4, .first_is_right = true, .brightness = 15}> Small;
typedef Matrix<{.select = PIN_B2(), .count = 2, .brightness = 0}> M;
typedef Matrix<{.select = PIN_B2(), .count = 2, .first_is_right = true, .mirror_x = true}> MirrorX;
typedef Matrix<{.select = PIN_B2(), .count = 2, .mirror_y = true, .swap_xy = true}> Swapped;
static_assert(D::count == 16 && Small::count == 8 && M::width == 16);

// Compile time results.  The same values as in the datasheet (code B font).
consteval uint8_t segments(char c) { return _font()[c - ' ']; }
static_assert(segments('0') == 0x7E && segments('1') == 0x30 && segments('2') == 0x6D);
static_assert(segments('3') == 0x79 && segments('4') == 0x33 && segments('5') == 0x5B);
static_assert(segments('6') == 0x5F && segments('7') == 0x70 && segments('8') == 0x7F);
static_assert(segments('9') == 0x7B && segments('-') == 0x01 && segments('E') == 0x4F);
static_assert(segments('H') == 0x37 && segments('L') == 0x0E && segments('P') == 0x67);

int main() {
  check::begin();
  puts("MAX7219 B2 2");
  D::init();
  puts("MAX7219 SETTINGS 7 7");
  puts("MAX7219 0 = 00 00 00 00 00 00 00 00");
  // DIG7 is the left digit
  D::print("HELP -1.2.3");
  puts("MAX7219 0 = ED B0 01 00 67 0E 4F 37");
  puts("MAX7219 1 = 00 00 00 00 00 00 00 79");
  D::print('.', '.', ' ', "."_flash, "abcdefghi");  // the last ones don't fit
  puts("MAX7219 0 = ED B0 01 00 67 0E 4F 37");
  puts("MAX7219 1 = 4F 3D 4E 1F 77 80 80 F9");
  D::move_to(1);
  D::print(uint8_t(0), ' ', text::Hex(uint8_t(0xA9)));
  puts("MAX7219 0 = ED B0 01 7B 77 00 7E 37");
  D::clear();
  puts("MAX7219 0 = 00 00 00 00 00 00 00 00");
  D::print(-12);
  puts("MAX7219 0 = 00 00 00 00 00 6D 30 01");

  D::clear();
  D::move_to(14);
  D::print("ABC.");  // The point belongs to the C, which doesn't fit.
  puts("MAX7219 1 = 1F 77 00 00 00 00 00 00");
  D::clear();
  D::print("8");
  D::write_segments(5, 1);
  D::print(".");  // must not be added to digit 5
  puts("MAX7219 0 = 00 00 01 00 00 00 80 7F");

  D::print_number<{.first = 8, .width = 8, .decimals = 2}>(-314);
  puts("MAX7219 1 = 33 30 F9 01 00 00 00 00");
  D::print_number<{.first = 8, .width = 8, .decimals = 2}>(uint8_t(5));
  puts("MAX7219 1 = 5B 7E FE 00 00 00 00 00");
  D::print_number<{.first = 8, .width = 8}>(uint32_t(12345678));
  puts("MAX7219 1 = 7F 70 5F 5B 33 79 6D 30");
  D::print_number<{.first = 8, .width = 8}>(uint32_t(123456789));
  puts("MAX7219 1 = 01 01 01 01 01 01 01 01");
  D::print_number<{.first = 12, .width = 4, .leading_zeros = true}>(int8_t(-7));
  D::print_number<{.first = 8, .width = 2}>(-12);
  D::print_number<{.first = 10, .width = 2}>(-5);
  puts("MAX7219 1 = 70 7E 7E 01 5B 01 01 01");
  D::print_number<{.first = 8, .width = 8}>(int16_t(-32768));
  puts("MAX7219 1 = 7F 5F 70 6D 79 01 00 00");
  D::print_number<{.first = 8, .width = 8, .decimals = 1, .leading_zeros = true}>(12);
  puts("MAX7219 1 = 6D B0 7E 7E 7E 7E 7E 7E");
  D::print_number(0);
  puts("MAX7219 0 = 00 00 00 00 00 00 00 00");
  puts("MAX7219 1 = 7E 00 00 00 00 00 00 00");
  D::set_brightness(200);
  puts("MAX7219 SETTINGS 7 15");
  D::turn_off();
  puts("MAX7219 OFF");
  D::turn_on();
  puts("MAX7219 1 = 7E 00 00 00 00 00 00 00");

  Small::init();
  puts("MAX7219 SETTINGS 3 15");
  Small::print("12345678");
  puts("MAX7219 0 = 7F 70 5F 5B 00 00 00 00");
  puts("MAX7219 1 = 33 79 6D 30 00 00 00 00");

  M::init();
  puts("MAX7219 SETTINGS 7 0");
  puts("MAX7219 0 = 00 00 00 00 00 00 00 00");
  M::set(0, 0);
  M::set(15, 7);
  M::set(9, 2);
  M::set(16, 0);  // outside
  M::set(0, 8);
  puts("MAX7219 0 = 00 00 00 00 00 00 00 00");
  M::show();
  puts("MAX7219 0 = 80 00 00 00 00 00 00 00");
  puts("MAX7219 1 = 00 00 40 00 00 00 00 01");
  check::equal("get", M::get(9, 2) && !M::get(9, 3) && !M::get(200, 0) && !M::get(0, 200), true);
  M::set(9, 2, false);
  check::equal("off", M::get(9, 2), false);
  constexpr uint8_t picture[8] = {0xC1, 0x02, 0, 0, 0, 0, 0, 0xFF};
  M::draw(4, 0, picture);
  M::show();
  puts("MAX7219 0 = 8C 00 00 00 00 00 00 0F");
  puts("MAX7219 1 = 10 20 00 00 00 00 00 F1");
  M::clear();
  M::draw(-1, 1, picture);
  M::draw(15, -1, picture);
  M::draw(300, 0, picture);
  M::draw(-300, 0, picture);
  M::show();
  puts("MAX7219 0 = 00 82 04 00 00 00 00 00");
  puts("MAX7219 1 = 00 00 00 00 00 00 01 00");

  MirrorX::init();
  MirrorX::set(0, 0);
  MirrorX::set(9, 1);
  MirrorX::show();
  puts("MAX7219 0 = 00 02 00 00 00 00 00 00");
  puts("MAX7219 1 = 01 00 00 00 00 00 00 00");
  Swapped::init();
  Swapped::set(1, 0);
  Swapped::set(8, 7);
  Swapped::show();
  puts("MAX7219 0 = 00 01 00 00 00 00 00 00");
  puts("MAX7219 1 = 80 00 00 00 00 00 00 00");
  check::end();
}
