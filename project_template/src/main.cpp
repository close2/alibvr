#include "ports.h"
#include "tasks.h"

using namespace alibvr;

typedef PIN_B5 Led;  // The led of an arduino

uint16_t blink(uint16_t) {
  Led::toggle();
  return clock::ms_to_units<200>();
}
ALIBVR_TASK(blink);

int main() {
  Led::DDR = ports::DataDirection::Output;
  for (;;) ALIBVR_EXEC_TASKS();
}

// Only once, at the end of the main file.
ALIBVR_IRQS();
