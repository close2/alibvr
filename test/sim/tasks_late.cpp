#include "check.h"
#include "tasks.h"

// Tasks which are executed too late, because another task needs a lot of time.
using namespace alibvr::clock;

volatile bool is_slow;
uint8_t runs_8, runs_16;
uint32_t last_8, longest_8, last_16, longest_16;

void remember(uint32_t& last, uint32_t& longest) {
  const uint32_t now = Clock;
  if (now - last > longest) longest = now - last;
  last = now;
}

uint8_t every_250(uint8_t) { remember(last_8, longest_8); runs_8++; return 250; }
ALIBVR_TASK(every_250);
uint16_t every_60000(uint16_t) { remember(last_16, longest_16); runs_16++; return 60000; }
ALIBVR_TASK(every_60000);

// The clock (16 bits) wraps around while this task is running.
void slow(uint8_t) {
  if (!is_slow) return;
  is_slow = false;
  const uint32_t start = Clock;
  while (!duration_passed(start, uint32_t(30000)));
}
ALIBVR_TASK(slow);

int main() {
  check::begin();
  ALIBVR_EXEC_TASKS();
  const uint32_t start = Clock;
  while (!duration_passed(start, uint32_t(50000))) ALIBVR_EXEC_TASKS();
  check::equal("uint8_t: in time", longest_8 >= 250 && longest_8 < 280, true);
  check::equal("uint16_t: only once until now", runs_16, 1);
  is_slow = true;
  ALIBVR_EXEC_TASKS();
  ALIBVR_EXEC_TASKS();
  check::equal("uint8_t: directly after the slow task", longest_8 < 30300, true);
  check::equal("uint16_t: directly after the slow task", runs_16, 2);
  check::equal("uint16_t: after 80000 units", longest_16 >= 80000 && longest_16 < 80400, true);
  while (runs_16 < 3) ALIBVR_EXEC_TASKS();
  check::equal("uint16_t: in time again", uint32_t(Clock) - last_16 < 100, true);
  check::equal("no other delays", longest_8 < 30300 && longest_16 < 80400, true);
  check::end();
}
ALIBVR_IRQS();
