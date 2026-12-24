#define F_CPU 8000000

#include "ports.h"
#include "power.h"

// [power_ex]
using namespace alibvr;

typedef PIN_C1 Led;

// Flashes every 4 seconds.  A battery lasts for years.
int main() {
  Led::DDR = ports::DataDirection::Output;
  for (;;) {
    Led::PORT = 1;
    power::power_down_for(watchdog::Timeout::Ms16);
    Led::PORT = 0;
    power::power_down_for(watchdog::Timeout::S4);
  }
}
ALIBVR_IRQS();
// [power_ex]
