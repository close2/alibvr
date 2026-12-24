#define F_CPU 8000000

#include "ports.h"
#include "timers.h"

using namespace alibvr;

// [timer_mini_task]
void flash();  // The timer needs the function, and the function the timer.
typedef timers::Timer<0, timers::Config{.task_a = flash}> Mini;
ALIBVR_TIMER(Mini);

// 200 us on, 1800 us off
void flash() {
  const bool on = !PIN_C1::PORT;
  PIN_C1::PORT = on;
  Mini::A::set(Mini::A::get() + (on ? Mini::us_to_ticks<200>() : Mini::us_to_ticks<1800>()));
}
// [timer_mini_task]

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Mini::init();
  for (;;);
}
ALIBVR_IRQS();
