#define F_CPU 8000000

#include "servo.h"
#include "tasks.h"

// [servo_ex]
using namespace alibvr;

typedef servo::Servos<servo::Config{}, PIN_D4, PIN_D7, PIN_B0> Servos;
ALIBVR_SERVOS(Servos);

uint32_t move(uint32_t) {
  static bool left = false;
  left = !left;
  Servos::set<PIN_D4>(left ? 1000 : 2000);  // in us
  return clock::ms_to_units<2000>();
}
ALIBVR_TASK(move);

int main() {
  Servos::init();
  Servos::set<PIN_D7>(1500);
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [servo_ex]
