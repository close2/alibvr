#define F_CPU 8000000

#include "ports.h"
#include "watchdog.h"

// «WATCHDOG_EX»
using namespace alibvr;

typedef PIN_C1 ErrorLed;

int main() {
  ErrorLed::DDR = ports::DataDirection::Output;
  // Did the program hang the last time?
  ErrorLed::PORT = watchdog::reset_cause().watchdog;

  watchdog::enable(watchdog::Timeout::S1);
  for (;;) {
    // ...
    watchdog::reset();  // At least once every second.
  }
}
/*¤*/
