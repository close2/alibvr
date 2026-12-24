// EXPECT: Timer1 is used by two subsystems
#include "servo.h"
#include "timers.h"
typedef alibvr::servo::Servos<{}, PIN_B0> S;
ALIBVR_SERVOS(S);
int main() {
  alibvr::timers::Timer<1, {}>::init();
  S::init();
}
ALIBVR_IRQS();
