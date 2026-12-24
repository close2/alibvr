// EXPECT: Timer1 is used by two subsystems
#include "input_capture.h"
#include "timers.h"
typedef alibvr::input_capture::InputCapture<> Capture;
ALIBVR_INPUT_CAPTURE(Capture);
int main() {
  Capture::init();
  alibvr::timers::Timer<1, {}>::init();
}
ALIBVR_IRQS();
