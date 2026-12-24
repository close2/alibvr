// EXPECT: Timer1 is used by two subsystems
#include "servo.h"
#include "stepper.h"
using namespace alibvr::stepper;
typedef Motors<{.timer = 1}, StepDirection<{.step = PIN_D4(), .direction = PIN_D5()}>> M;
ALIBVR_STEPPER(M);
typedef alibvr::servo::Servos<{}, PIN_B0> S;
ALIBVR_SERVOS(S);
int main() {
  M::init();
  S::init();
}
ALIBVR_IRQS();
