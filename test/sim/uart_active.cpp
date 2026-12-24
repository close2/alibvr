#include "check.h"
#include "uart.h"

// tx_active_task: is the transmitter switched on for exactly one time, and as
// long as something is sent?
using namespace alibvr;
using namespace alibvr::uart;

volatile uint8_t on, off, too_early;
void active(bool is_active) {
  if (is_active) on = on + 1;
  else {
    off = off + 1;
    if (!(UCSR0A & _BV(UDRE0))) too_early = too_early + 1;
  }
}

typedef Uart<Config{.baud = F_CPU / 16 / 26, .tx_buffer = 10, .tx_active_task = active,
                    .max_baud_error = 1000}> Serial;
ALIBVR_UART(Serial);

int main() {
  Serial::init();
  const bool nothing = on == 0 && off == 0;
  Serial::print("this text is longer than the buffer\n"_flash);
  const bool still_active = on == 1 && off == 0;
  Serial::flush();
  const bool finished = on == 1 && off == 1;
  Serial::print("again\n"_flash);
  Serial::flush();
  const bool twice = on == 2 && off == 2;

  cli();
  Serial::print("without irqs, longer than the buffer\n"_flash);
  Serial::flush();
  const bool without_irqs = on == 3 && off == 3;
  sei();
  Serial::flush();
  const bool not_again = on == 3 && off == 3;

  check::begin();
  check::equal("nothing is active", nothing, true);
  check::equal("active while sending", still_active, true);
  check::equal("finished", finished, true);
  check::equal("twice", twice, true);
  check::equal("without irqs", without_irqs, true);
  check::equal("only once", not_again, true);
  check::equal("too early", too_early, 0);
  check::end();
}
ALIBVR_IRQS();
