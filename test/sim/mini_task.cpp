#include "check.h"
#include "clock.h"
#include "ports.h"
#include "timers.h"

// Timer0 is shared with the clock.  Same as doc/code/src/timer_mini_task.cpp
using namespace alibvr;

constexpr uint16_t us(uint16_t ticks) { return ticks * 64000000ull / F_CPU; }

void flash();
typedef timers::Timer<0, {.task_a = flash}> Mini;
ALIBVR_TIMER(Mini);
void flash() {
  const bool on = !PIN_C1::PORT;
  PIN_C1::PORT = on;
  Mini::A::set(Mini::A::get() + (on ? 25 : 200));
}

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  check::begin();
  Mini::init();
  for (uint32_t i = 0; i < F_CPU / 100; i++) asm volatile("nop");
  const uint16_t before = clock::Clock;
  printf("HIGH C1 %u\n", us(25));
  printf("PERIOD C1 %u\n", us(225));
  check::equal("the clock is running", uint16_t(clock::Clock) != before, true);
  check::end();
}
ALIBVR_IRQS();
