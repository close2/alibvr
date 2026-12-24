#define F_CPU 8000000

#include "spi.h"

// [spi_ex]
using namespace alibvr;
using namespace alibvr::spi;

// An analog to digital converter with 12 bits (MCP3208)
typedef Device<PIN_C0, Config{.max_frequency = 1000000, .mode = 0}> Adc;

uint16_t read_adc(uint8_t channel) {
  const auto adc = Adc::select();
  adc.transfer(0b110 | channel >> 2);
  const uint8_t high = adc.transfer(channel << 6);
  const uint8_t low = adc.transfer();
  return (high & 0xF) << 8 | low;
}  // Not selected any more.

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Adc::init();
  for (;;) PIN_C1::PORT = read_adc(0) > 2047;
}
// [spi_ex]
