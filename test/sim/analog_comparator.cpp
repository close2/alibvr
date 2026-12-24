#include "check.h"
#include "analog_comparator.h"
#include "input_capture.h"

using namespace alibvr;
using namespace alibvr::analog_comparator;

volatile uint8_t calls;
void on_edge() { calls = calls + 1; }

typedef Comparator<{.task = on_edge}> Both;
typedef Comparator<{.positive = Positive::V1_1, .edge = Edge::Rising, .task = on_edge}> Reference;
typedef Comparator<{.negative = PIN_ADC3(), .edge = Edge::Falling, .task = on_edge}> Multiplexer;
typedef Comparator<{.trigger_input_capture = true}> Capture;
ALIBVR_ANALOG_COMPARATOR(Both);  // All three have the same task
static_assert(!Capture::has_task);

typedef input_capture::InputCapture<{.measure = input_capture::Measure::Pulse}> Pulse;
ALIBVR_INPUT_CAPTURE(Pulse);

void voltage(const char* input, unsigned value) {
  printf("MILLIVOLT %s %u\n", input, value);
  __builtin_avr_delay_cycles(20);
}

void calls_are(const char* name, uint8_t expected) {
  const uint8_t value = calls;
  calls = 0;
  check::equal(name, value, expected);
}

int main() {
  check::begin();
  voltage("AIN0", 1000);
  voltage("AIN1", 2000);
  Both::init();
  calls_are("no irq without a change", 0);
  check::equal("lower", Both::is_higher(), false);
  check::equal("digital inputs", DIDR1, _BV(AIN0D) | _BV(AIN1D));
  voltage("AIN0", 3000);
  calls_are("rising", 1);
  check::equal("higher", Both::is_higher(), true);
  voltage("AIN1", 4000);
  calls_are("falling", 1);
  Both::turn_off();
  voltage("AIN1", 0);
  calls_are("turned off", 0);
  check::equal("digital inputs are on again", DIDR1, 0);

  Reference::init();
  calls = 0;
  check::equal("reference", Reference::is_higher(), true);
  voltage("AIN1", 1200);
  check::equal("lower than 1.2 V", Reference::is_higher(), false);
  calls_are("wrong edge", 0);
  voltage("AIN1", 1000);
  calls_are("rising edge", 1);
  check::equal("AIN0 isn't used", DIDR1, _BV(AIN1D));
  Reference::turn_off();

  ADCSRA |= _BV(ADEN);  // Somebody has used the adc
  voltage("AIN0", 2000);
  voltage("AIN1", 5000);
  voltage("ADC3", 1000);
  voltage("ADC2", 5000);
  Multiplexer::init();
  calls = 0;
  check::equal("adc input", Multiplexer::is_higher(), true);
  check::equal("the adc is off", ADCSRA & _BV(ADEN), 0);
  check::equal("only this input", DIDR0, _BV(ADC3D));
  voltage("ADC3", 3000);
  calls_are("falling edge", 1);
  voltage("ADC3", 1000);
  calls_are("not the rising edge", 0);
  Multiplexer::turn_off();
  check::equal("multiplexer is off", DIDR0 | (ADCSRB & _BV(ACME)), 0);

  // The length of a pulse, measured by Timer1
  voltage("AIN0", 0);
  voltage("AIN1", 1000);
  Pulse::init();
  Capture::init();
  check::equal("no capture without a change", Pulse::pulse().has_value(), false);
  puts("MILLIVOLT AIN0 2000 700 0");
  __builtin_avr_delay_cycles(F_CPU / 1000);
  const uint32_t pulse = Pulse::to_us(Pulse::pulse().value_or(0));
  check::equal("input capture", pulse >= 698 && pulse <= 702, true);
  check::end();
}
ALIBVR_IRQS();
