#define F_CPU 8000000

#include "input_capture.h"
#include "tasks.h"
#include "uart.h"

// [input_capture_ex]
using namespace alibvr;

// The signal of a fan: two pulses per rotation.
typedef input_capture::InputCapture<{
  .noise_canceler = true,
  .pull_up = ports::PullUp::On
}> Fan;  // PIN_ICP1
ALIBVR_INPUT_CAPTURE(Fan);

typedef uart::Uart<{}> Serial;

uint32_t print_speed(uint32_t) {
  if (const auto frequency = Fan::frequency()) {
    Serial::print(*frequency * 60 / 2, " rpm\r\n");
  } else {
    Serial::print("stopped\r\n");
  }
  return clock::ms_to_units<1000>();
}
ALIBVR_TASK(print_speed);

int main() {
  Fan::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [input_capture_ex]
