#include "check.h"
#include "power.h"
#include "watchdog.h"

// Restarts the avr a few times.
using namespace alibvr;
using watchdog::Timeout;

[[gnu::section(".noinit")]] uint8_t starts;

void wait_ms(uint16_t ms) {
  while (ms--) for (uint16_t i = 0; i < F_CPU / 6000; i++) asm volatile("nop");
}

int main() {
  const watchdog::ResetCause cause = watchdog::reset_cause();
  const uint8_t wdtcsr = WDTCSR;
  check::begin();
  check::equal("the watchdog is off", wdtcsr & (_BV(WDE) | _BV(WDIE)), 0);
  if (!cause.watchdog) {
    starts = 0;
    puts("first start");
    watchdog::enable(Timeout::Ms250);
    for (uint8_t i = 0; i < 10; i++) {
      wait_ms(100);
      watchdog::reset();
    }
    puts("ok   still running");
    watchdog::disable();
    wait_ms(500);
    puts("ok   disabled");
    watchdog::enable(Timeout::Ms64);
    wait_ms(500);
    puts("FAIL not restarted");
  }
  starts++;
  printf("ok   start %d\n", starts);
  if (starts == 1) watchdog::restart();
  check::equal("restarts", starts, 2);

  // Sleeping
  ADCSRA = _BV(ADEN);
  TIMSK0 = 0;
  TCCR1B = _BV(CS12);  // F_CPU / 256.  Continues to run in the simulator.
  TCNT1 = 0;
  power::power_down_for(Timeout::Ms125);
  const uint32_t ms = uint32_t(TCNT1) * 256 / (F_CPU / 1000);
  check::equal("125 ms", ms > 110 && ms < 140, true);
  check::equal("the watchdog is off", WDTCSR & (_BV(WDE) | _BV(WDIE)), 0);
  check::equal("the adc is on", ADCSRA & _BV(ADEN), _BV(ADEN));
  check::equal("sleeping is disabled", SMCR & _BV(SE), 0);

  watchdog::enable(Timeout::S2);
  const uint8_t enabled = WDTCSR;
  power::power_down_for(Timeout::Ms32);
  check::equal("the watchdog is restored", WDTCSR, enabled);
  watchdog::disable();
  check::end();
}
ALIBVR_IRQS();
