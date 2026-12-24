#include "check.h"
#include "tasks.h"

using namespace alibvr::clock;

uint8_t runs_a, runs_b, runs_lambda, order[3], position;
uint16_t runs_void;

uint16_t a(uint16_t) { runs_a++; return us_to_units<20000>(); }
ALIBVR_TASK(a);

uint32_t b(uint32_t) { runs_b++; return ms_to_units<50>(); }
ALIBVR_TASK(b);

void always(uint8_t) { runs_void++; }
ALIBVR_TASK(always);

ALIBVR_TASK([](uint32_t) -> uint32_t { runs_lambda++; return ms_to_units<30>(); });

struct Class { static uint64_t run(uint64_t) { return ms_to_units<1000>(); } };
ALIBVR_TASK(Class::run);

// More than the 16 tasks which were possible with C++11.
#define T(n) uint8_t t##n(uint8_t) { return 100; } ALIBVR_TASK(t##n)
T(1); T(2); T(3); T(4); T(5); T(6); T(7); T(8); T(9); T(10);
T(11); T(12); T(13); T(14); T(15); T(16); T(17); T(18); T(19); T(20);

int main() {
  check::begin();
  const uint32_t start = Clock;
  while (!duration_passed(start, ms_to_units<195>())) ALIBVR_EXEC_TASKS();
  check::equal("every 20 ms", runs_a, 10);
  check::equal("every 50 ms", runs_b, 4);
  check::equal("lambda every 30 ms", runs_lambda, 7);
  check::equal("void task is always executed", runs_void > 100, true);
  check::end();
}
ALIBVR_IRQS();
