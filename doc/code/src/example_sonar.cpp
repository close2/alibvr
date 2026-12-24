#define F_CPU 8000000

#include "sonar.h"
#include "tasks.h"
#include "uart.h"

// [sonar_ex]
using namespace alibvr;

typedef sonar::Sonar<{.trigger = PIN_B1(), .echo = PIN_D3()}> Sonar;
ALIBVR_SONAR(Sonar);
typedef uart::Uart<{}> Serial;

uint32_t measure(uint32_t) {
  // The result of the measurement which was started last time
  if (const auto distance = Sonar::read()) Serial::print(*distance, " mm\r\n");
  Sonar::start();
  return clock::ms_to_units<100>();
}
ALIBVR_TASK(measure);

int main() {
  Sonar::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [sonar_ex]
