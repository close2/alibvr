// EXPECT: timeout_us doesn't fit into 31 bits
#include "input_capture.h"
typedef alibvr::input_capture::InputCapture<{.timeout_us = 1000000000}> Capture;
ALIBVR_INPUT_CAPTURE(Capture);
int main() { Capture::init(); }
ALIBVR_IRQS();
