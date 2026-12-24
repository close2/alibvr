// EXPECT: Timer1 is needed by alibvr::servo::Servos
#include "servo.h"
#include "timers.h"
typedef alibvr::servo::Servos<alibvr::servo::Config{}, PIN_B0> S;
ALIBVR_SERVOS(S);
int main() {
  alibvr::timers::Timer<1, alibvr::timers::Config{}>::init();
  S::init();
}
ALIBVR_IRQS();
