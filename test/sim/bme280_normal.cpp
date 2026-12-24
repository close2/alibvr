// DEVICES: bme280
// Mode::Normal and the pressure with 64 bits.
#include "bme280.h"
#include "check.h"

using namespace alibvr;
using namespace alibvr::bme280;

typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef Sensor<Bus, {
  .address = 0x77,
  .mode = Mode::Normal,
  .temperature = Oversampling::X2,
  .pressure = Oversampling::X4,
  .humidity = Oversampling::X4,
  .filter = Filter::X8,
  .pause = Pause::Ms10,
  .precise_pressure = true
}> Precise;

int main() {
  check::begin();
  Bus::init();
  puts("BME 77 60");
  check::equal("init", Precise::init() == twi::Result::Ok, true);
  puts("BME REG F2 = 03");
  puts("BME REG F4 = 4F CC");
  for (uint8_t calibration = 0; calibration < 2; calibration++) {
    printf("BME CAL %u\n", calibration);
    check::equal("new calibration", Precise::init() == twi::Result::Ok, true);
    for (const uint32_t t : {0x4F000ul, 0x64000ul, 0x6C500ul, 0x7B000ul, 0x91000ul, 0xAB500ul}) {
      for (const uint32_t p : {0x4F000ul, 0x60000ul, 0x80000ul, 0xA8000ul}) {
        printf("BME RAW %lX %lX 7000\n", t, p);
        // Until a measurement has started and finished with the new value
        __builtin_avr_delay_cycles((2 * Precise::duration_ms + 10) * (F_CPU / 1000));
        const auto v = Precise::read();
        if (!v) puts("FAIL no result");
        else printf("BME CHECK %d %lu %u 1\n", v->temperature, v->pressure, v->humidity);
      }
    }
  }
  check::end();
}
