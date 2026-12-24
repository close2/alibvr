#include "decimal.h"
#include "ds18b20.h"
#include "tasks.h"
#include "uart.h"

// [ds18b20_ex]
using namespace alibvr;

typedef onewire::Bus<PIN_D4> Bus;
typedef ds18b20::Sensors<Bus> Sensor;
typedef uart::Uart<{}> Serial;

uint32_t measure(uint32_t) {
  if (!Sensor::is_finished()) return clock::ms_to_units<10>();
  // The result of the measurement which was started last time
  if (const auto temperature = Sensor::read()) {
    Serial::print(text::decimal<1>(temperature->tenths()), " C\r\n");
  }
  if (Sensor::start() != onewire::Result::Ok) Serial::print("no sensor\r\n");
  return Sensor::measurement_units;
}
ALIBVR_TASK(measure);

int main() {
  Sensor::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [ds18b20_ex]
