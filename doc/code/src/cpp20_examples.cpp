#define F_CPU 8000000

// Code for the documentation in cpp/
#include <algorithm>
#include <array>
#include <chrono>
#include <optional>

#include <avr/pgmspace.h>

#include "ports.h"
#include "tasks.h"

using namespace alibvr;

typedef PIN_C2 Led;

// [ex_static_assert]
static_assert(clock::ms_to_units<1000>() == 125'000);  // 8 MHz / 64
static_assert(clock::duration_passed<uint8_t>(250, 4, 9));  // 250 → 4 are 10 units
// [ex_static_assert]

// [ex_chrono]
using namespace std::chrono_literals;
typedef std::chrono::duration<uint16_t, std::ratio<64, F_CPU>> Units;
static_assert(std::chrono::duration_cast<Units>(100ms).count() ==
              clock::ms_to_units<100>());
// [ex_chrono]

// [ex_lambda_task]
ALIBVR_TASK([](uint16_t) -> uint16_t {
  Led::toggle();
  return clock::ms_to_units<300>();
});
// [ex_lambda_task]

// [ex_concept_use]
template <ports::IsPin Pin>
void pulse() {
  Pin::PORT = 1;
  Pin::PORT = 0;
}
// [ex_concept_use]

// [ex_optional]
std::optional<uint8_t> read_uart() {
  if (UCSR0A & _BV(RXC0)) return UDR0;
  return std::nullopt;
}
// [ex_optional]

// [ex_table]
constexpr std::array<uint8_t, 16> squares PROGMEM = [] {
  std::array<uint8_t, 16> table{};
  for (uint8_t i = 0; i < table.size(); i++) table[i] = i * i;
  return table;
}();
// [ex_table]

int main() {
  Led::DDR = ports::DataDirection::Output;
  for (;;) {
    ALIBVR_EXEC_TASKS();

    // [ex_optional_use]
    if (auto byte = read_uart()) {
      OCR1AL = pgm_read_byte(&squares[*byte % 16]);
      pulse<PIN_B1>();
    }
    // [ex_optional_use]

    // [ex_volatile]
    OCR1BL = std::min(uint8_t(PINB), uint8_t(100));
    // [ex_volatile]
  }
}

ALIBVR_IRQS();
