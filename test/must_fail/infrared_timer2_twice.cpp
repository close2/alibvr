// EXPECT: Timer2 is used by two subsystems
#include "infrared.h"
#include "timers.h"
int main() {
  alibvr::timers::Timer<2, {}>::init();
  alibvr::infrared::Sender<>::init();
}
ALIBVR_IRQS();
