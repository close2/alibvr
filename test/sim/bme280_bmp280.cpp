// DEVICES: bme280
// A BMP280 has no humidity.  Not everything has to be used.
#include "bme280.h"
#include "check.h"

using namespace alibvr;
using namespace alibvr::bme280;

typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef Sensor<Bus> Default;
typedef Sensor<Bus, {.pressure = Oversampling::Off, .humidity = Oversampling::Off}> Thermometer;
typedef Sensor<Bus, {.address = 0x77}> Other;

int main() {
  check::begin();
  Bus::init();
  puts("BME 76 58");
  check::equal("init", Default::init() == twi::Result::Ok, true);
  check::equal("start", Default::start() == twi::Result::Ok, true);
  while (Default::is_measuring());
  auto v = Default::read();
  check::equal("temperature", v->temperature, 2508);
  check::equal("pressure", v->pressure, 100656);
  check::equal("humidity", v->humidity, 0);

  const bool ok = Thermometer::init() == twi::Result::Ok && Thermometer::start() == twi::Result::Ok;
  puts("BME REG F4 = 21");
  check::equal("only temperature", ok, true);
  while (Thermometer::is_measuring());
  v = Thermometer::read();
  check::equal("temperature", v->temperature, 2508);
  check::equal("no pressure and humidity", v->pressure || v->humidity, false);

  puts("BME 77 61");  // a BME680
  check::equal("wrong id", Other::init() == twi::Result::NoDevice, true);
  check::end();
}
