#define F_CPU 8000000

#include "clock.h"
#include "nrf24.h"
#include "uart.h"

// [nrf24_ex]
using namespace alibvr;

typedef nrf24::Radio<{
  .ce = PIN_B0(),
  .select = PIN_B1(),
  .address = 0x7365726901,  // The other avr has the address 0x7365726902
  .channel = 90
}> Radio;

typedef uart::Uart<{}> Serial;

struct Measurement {
  uint8_t sensor;
  int16_t temperature;
};

int main() {
  Serial::init();
  Radio::init();
  if (!Radio::is_connected()) Serial::print("no radio\r\n");
  Radio::listen();

  uint32_t last = clock::Clock;
  for (;;) {
    if (const auto m = Radio::receive<Measurement>()) {
      Serial::print("sensor ", m->sensor, ": ", m->temperature, "\r\n");
    }
    if (clock::duration_passed(last, clock::ms_to_units<2000>())) {
      last = clock::Clock;
      const Measurement m{.sensor = 1, .temperature = 215};
      if (Radio::send(0x7365726902, m) != nrf24::Result::Ok) Serial::print("not received\r\n");
    }
  }
}
ALIBVR_IRQS();
// [nrf24_ex]
