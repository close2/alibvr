#include "check.h"
#include "adc.h"
#include "tasks.h"

// Idle mode starts a conversion if the adc is turned on, and its irq wakes the avr up again.
// This is why ALIBVR_SLEEP_IF_IDLE doesn't sleep in this case.
using namespace alibvr;
using namespace alibvr::clock;

ALIBVR_SLEEP_IF_IDLE();

uint16_t passes;
void count_passes(uint8_t) { passes++; }
ALIBVR_TASK(count_passes);

uint16_t every_10ms(uint16_t) { return ms_to_units<10>(); }
ALIBVR_TASK(every_10ms);

volatile uint16_t conversions, result;
typedef adc::Adc<{.ref = adc::Ref::V1_1, .input = PIN_ADC2(), .task = [](uint16_t value) {
  conversions = conversions + 1;
  result = value;
}}> Adc;
ALIBVR_ADC(Adc);

uint16_t run() {
  passes = 0;
  const uint32_t start = Clock;
  while (!duration_passed(start, ms_to_units<100>())) ALIBVR_EXEC_TASKS();
  return passes;
}

int main() {
  check::begin();
  puts("VOLTAGE 2 550");
  const uint16_t expected = ms_to_units<100>() / 256 + 25;
  check::equal("sleeps", run() <= expected, true);
  Adc::init();
  check::equal("the adc prevents sleeping", run() > 3 * expected, true);
  check::equal("no unwanted conversions", conversions, 0);
  Adc::start_adc_10bit();
  run();
  check::equal("one conversion", conversions, 1);
  check::equal("result", uint16_t(result - 510) <= 4, true);
  Adc::turn_off();
  check::equal("sleeps again", run() <= expected, true);
  check::end();
}
ALIBVR_IRQS();
