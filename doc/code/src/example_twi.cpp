#define F_CPU 8000000

#include "twi.h"
#include "uart.h"

// [twi_ex]
using namespace alibvr;

typedef twi::Master<> Bus;  // 100 kHz
typedef twi::Device<Bus, 0x48> Lm75;  // A temperature sensor
typedef uart::Uart<uart::Config{}> Serial;

int main() {
  Bus::init();
  Serial::init();
  for (;;) {
    // Register 0 has two bytes.  The first one contains whole degrees.
    if (const auto temperature = Lm75::read_register<int16_t>(0)) {
      Serial::print(*temperature / 256, " C\r\n");
    } else {
      Serial::print("no sensor\r\n");
    }
  }
}
// [twi_ex]
