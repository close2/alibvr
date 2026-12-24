// EXPECT: Unit B of Timer0 is needed by ALIBVR_SLEEP_IF_IDLE
#include "tasks.h"
#include "timers.h"
using namespace alibvr::timers;
ALIBVR_SLEEP_IF_IDLE();
int main() {
  Timer<0, Config{.mode = Mode::FastPwm, .output_b = Output::NonInverting}>::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
