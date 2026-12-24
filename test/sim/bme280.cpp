#include "bme280.h"
#include "check.h"

using namespace alibvr;
using namespace alibvr::bme280;

// The example of the BMP280 datasheet
constexpr _Calibration example = {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
constexpr int32_t fine = _fine_temperature(example, 519888);
static_assert(fine == 128422 && _temperature(fine) == 2508);
static_assert(_pressure(example, fine, 415148) == 100656);  // 100653.27 with floating point
static_assert(_precise_pressure(example, fine, 415148) == 100653);

typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef Sensor<Bus> Default;
typedef Sensor<Bus, {
  .address = 0x77,
  .mode = Mode::Normal,
  .temperature = Oversampling::X2,
  .pressure = Oversampling::X16,
  .humidity = Oversampling::X4,
  .filter = Filter::X8,
  .pause = Pause::Ms10,
  .precise_pressure = true
}> Precise;
static_assert(Default::duration_ms == 10);  // 9.3
static_assert(Precise::duration_ms == 53);  // 1.25 + 4.6 + 37.375 + 9.775
static_assert(Sensor<Bus, {.pressure = Oversampling::Off, .humidity = Oversampling::Off}>::duration_ms == 4);

void check_value(uint8_t tolerance, const std::optional<Values>& v) {
  if (!v) puts("FAIL no result");
  else printf("BME CHECK %d %lu %u %u\n", v->temperature, v->pressure, v->humidity, tolerance);
}

int main() {
  check::begin();
  Bus::init();
  check::equal("no sensor", Default::init() == twi::Result::NoDevice, true);
  check::equal("no sensor: read", Default::read().has_value(), false);
  check::equal("no sensor: start", Default::start() == twi::Result::NoDevice, true);
  check::equal("no sensor: measuring", Default::is_measuring(), false);

  puts("BME 76 60");
  check::equal("init", Default::init() == twi::Result::Ok, true);
  puts("BME REG F2 = 01");
  puts("BME REG F4 = 00 A0");  // sleeps
  check::equal("sleeps", Default::is_measuring(), false);
  puts("BME COUNT 0");
  check::equal("start", Default::start() == twi::Result::Ok, true);
  const bool is_measuring = Default::is_measuring();
  puts("BME REG F4 = 25");
  __builtin_avr_delay_cycles(Default::duration_ms * (F_CPU / 1000));
  check::equal("measuring", is_measuring, true);
  check::equal("finished", Default::is_measuring(), false);
  puts("BME COUNT 1");
  check_value(4, Default::read());

  for (uint8_t calibration = 0; calibration < 2; calibration++) {
    printf("BME CAL %u\n", calibration);
    check::equal("new calibration", Default::init() == twi::Result::Ok, true);
    // About -40, -10, 0, 20, 50, 85 degrees
    for (const uint32_t t : {0x4F000ul, 0x64000ul, 0x6C500ul, 0x7B000ul, 0x91000ul, 0xAB500ul}) {
      for (const uint32_t p : {0x4F000ul, 0x60000ul, 0x80000ul, 0xA8000ul}) {
        // Including values which are lower than 0 % and higher than 100 %
        const uint16_t h = uint16_t(p >> 4) + uint16_t(t >> 5);
        printf("BME RAW %lX %lX %X\n", t, p, h);
        if (Default::start() != twi::Result::Ok) puts("FAIL start");
        while (Default::is_measuring());
        check_value(8, Default::read());
      }
    }
    for (const uint16_t h : {0u, 0x4000u, 0x5000u, 0x6000u, 0x7000u, 0x8000u, 0x9000u, 0xA000u, 0xFFFFu}) {
      printf("BME RAW 7B000 60000 %X\n", h);
      if (Default::start() != twi::Result::Ok) puts("FAIL start");
      while (Default::is_measuring());
      check_value(8, Default::read());
    }
  }
  check::end();
}
