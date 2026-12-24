#define F_CPU 8000000

#include "bme280.h"
#include "tasks.h"
#include "uart.h"

// [bme280_ex]
using namespace alibvr;

typedef twi::Master<> Bus;
typedef bme280::Sensor<Bus> Sensor;
typedef uart::Uart<{.tx_buffer = 63}> Serial;
ALIBVR_UART(Serial);

uint32_t measure(uint32_t) {
  static bool is_started = false;
  if (is_started) {
    if (const auto v = Sensor::read()) {
      Serial::print(v->temperature / 100, " C, ", v->pressure / 100, " hPa, ",
                    v->humidity / 100, " %\r\n");
    }
  }
  is_started = !is_started && Sensor::start() == twi::Result::Ok;
  return is_started ? clock::ms_to_units<Sensor::duration_ms>() : clock::ms_to_units<10000>();
}
ALIBVR_TASK(measure);

int main() {
  Bus::init();
  Serial::init();
  if (Sensor::init() != twi::Result::Ok) Serial::print("no sensor\r\n");
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [bme280_ex]
