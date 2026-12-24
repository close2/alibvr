#define F_CPU 8000000

#include "bme280.h"

using namespace alibvr;

typedef twi::Master<> Bus;

// [bme280_weather]
using namespace bme280;

// Measures every second.  read() always returns the last result.
typedef Sensor<Bus, {
  .address = 0x77,
  .mode = Mode::Normal,
  .temperature = Oversampling::X2,
  .pressure = Oversampling::X16,
  .humidity = Oversampling::Off,
  .filter = Filter::X16,
  .pause = Pause::Ms1000,
  .precise_pressure = true
}> Barometer;
// [bme280_weather]

int main() {
  Bus::init();
  if (Barometer::init() != twi::Result::Ok) return 1;
  for (;;) if (const auto values = Barometer::read()) PIN_B0::PORT = values->pressure > 101325;
}
