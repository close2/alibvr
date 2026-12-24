#include "check.h"
#include "tasks.h"

// Pauses which are shorter than one overflow of Timer0 (256 units).
using namespace alibvr::clock;

ALIBVR_SLEEP_IF_IDLE();

uint16_t passes;
void count_passes(uint8_t) { passes++; }
ALIBVR_TASK(count_passes);

template <typename T, T pause>
struct Periodic {
  static inline uint8_t runs = 0;
  static inline T due = 0;
  static inline T longest_delay = 0;

  static T run(T now) {
    if (runs++) {
      const T delay = now - due;
      if (delay > longest_delay) longest_delay = delay;
    }
    due = now + pause;
    return pause;
  }
};
typedef Periodic<uint16_t, 100> Every100;
ALIBVR_TASK(Every100::run);
typedef Periodic<uint8_t, 240> Every240;
ALIBVR_TASK(Every240::run);

int main() {
  check::begin();
  // The first pass starts at an arbitrary time
  const uint16_t start = Clock;
  while (!duration_passed(start, 10010u)) ALIBVR_EXEC_TASKS();
  printf("delays: %u %u, passes: %u\n", Every100::longest_delay, Every240::longest_delay, passes);
  check::equal("every 100 units", Every100::runs >= 95, true);
  check::equal("every 240 units", Every240::runs >= 40, true);
  check::equal("100 units: wakes up precisely", Every100::longest_delay <= 6, true);
  check::equal("240 units: wakes up precisely", Every240::longest_delay <= 6, true);
  check::equal("sleeps", passes <= 2 * (100 + 42 + 40), true);
  check::end();
}
ALIBVR_IRQS();
