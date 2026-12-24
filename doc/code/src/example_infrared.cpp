#define F_CPU 8000000

#include "infrared.h"
#include "uart.h"

// [infrared_ex]
using namespace alibvr;

typedef uart::Uart<{}> Serial;
typedef infrared::Receiver<PIN_D4> Remote;
ALIBVR_INFRARED(Remote);

int main() {
  Serial::init();
  Remote::init();
  for (;;) {
    if (const auto code = Remote::read()) {
      if (code->is_repeat) Serial::print("...\r\n");
      else Serial::print(code->address, ": ", code->command, "\r\n");
    }
  }
}
ALIBVR_IRQS();
// [infrared_ex]
