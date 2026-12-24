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

// «EX_STATIC_ASSERT»
static_assert(clock::ms_to_units<1000>() == 125'000);  // 8 MHz / 64
static_assert(clock::duration_passed<uint8_t>(250, 4, 9));  // 250 → 4 are 10 units
/*¤*/

// «EX_CHRONO»
using namespace std::chrono_literals;
typedef std::chrono::duration<uint16_t, std::ratio<64, F_CPU>> Units;
static_assert(std::chrono::duration_cast<Units>(100ms).count() ==
              clock::ms_to_units<100>());
/*¤*/

// «EX_LAMBDA_TASK»
ALIBVR_TASK([](uint16_t) -> uint16_t {
  Led::toggle();
  return clock::ms_to_units<300>();
});
/*¤*/

// «EX_CONCEPT_USE»
template <ports::IsPin Pin>
void pulse() {
  Pin::PORT = 1;
  Pin::PORT = 0;
}
/*¤*/

// «EX_OPTIONAL»
std::optional<uint8_t> read_uart() {
  if (UCSR0A & _BV(RXC0)) return UDR0;
  return std::nullopt;
}
/*¤*/

// «EX_TABLE»
constexpr std::array<uint8_t, 16> squares PROGMEM = [] {
  std::array<uint8_t, 16> table{};
  for (uint8_t i = 0; i < table.size(); i++) table[i] = i * i;
  return table;
}();
/*¤*/

int main() {
  Led::DDR = ports::DataDirection::Output;
  for (;;) {
    ALIBVR_EXEC_TASKS();

    // «EX_OPTIONAL_USE[^    ,]»
    if (auto byte = read_uart()) {
      OCR1AL = pgm_read_byte(&squares[*byte % 16]);
      pulse<PIN_B1>();
    }
    /*¤*/

    // «EX_VOLATILE[^    ,]»
    OCR1BL = std::min(uint8_t(PINB), uint8_t(100));
    /*¤*/
  }
}

ALIBVR_IRQS();
