// EXPECT: The prescale must be 1, 8, 64, 256 or 1024
#include "input_capture.h"
using namespace alibvr::input_capture;
typedef InputCapture<{.prescale = ClockSelect::Clock32}> Capture;
ALIBVR_INPUT_CAPTURE(Capture);
int main() { Capture::init(); }
ALIBVR_IRQS();
