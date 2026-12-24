#define F_CPU 8000000

#include "decimal.h"
#include "dht.h"
#include "tasks.h"
#include "uart.h"

// [dht_ex]
using namespace alibvr;

typedef dht::Sensor<PIN_D4> Sensor;  // A DHT22
typedef uart::Uart<{}> Serial;

uint32_t measure(uint32_t) {
  if (const auto result = Sensor::read()) {
    Serial::print(text::decimal<1>(result->temperature), " C, ",
                  text::decimal<1>(result->humidity), " %\r\n");
  } else {
    Serial::print("no answer\r\n");
  }
  return clock::ms_to_units<2500>();
}
ALIBVR_TASK(measure);

int main() {
  Sensor::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [dht_ex]
