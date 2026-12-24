#define F_CPU 8000000

#include "max7219.h"

#include <util/delay.h>

using namespace alibvr;

// [max7219_matrix]
// 4 modules: 32 x 8 pixels
typedef max7219::Matrix<{.select = PIN_B1(), .count = 4}> Matrix;

constexpr uint8_t heart[8] = {
  0b01100110,
  0b11111111,
  0b11111111,
  0b11111111,
  0b01111110,
  0b00111100,
  0b00011000,
  0b00000000
};

// Moves a heart from the right to the left side.
void scroll() {
  for (int8_t x = Matrix::width; x > -8; x--) {
    Matrix::clear();
    Matrix::draw(x, 0, heart);
    Matrix::show();
    _delay_ms(50);
  }
}
// [max7219_matrix]

// [max7219_orientation]
void find_orientation() {
  Matrix::clear();
  for (uint8_t x = 0; x < 6; x++) Matrix::set(x, 0);  // a long line
  for (uint8_t y = 0; y < 3; y++) Matrix::set(0, y);  // and a short one
  Matrix::show();
}
// [max7219_orientation]

// [max7219_print]
typedef max7219::Digits<{.select = PIN_B2(), .count = 2, .brightness = 3}> Digits;

void show_time(uint8_t hours, uint8_t minutes) {
  Digits::print_number<{.first = 0, .width = 2}>(hours);
  Digits::write_segments(2, 0b00000001);  // -
  Digits::print_number<{.first = 3, .width = 2, .leading_zeros = true}>(minutes);
}

void show_error(uint8_t code) {
  Digits::clear();
  Digits::print("Err. "_flash, code);
}
// [max7219_print]

int main() {
  Matrix::init();
  Digits::init();
  find_orientation();
  _delay_ms(5000);
  show_error(12);
  for (uint8_t minutes = 0;; minutes++) {
    show_time(9, minutes % 60);
    scroll();
  }
}
