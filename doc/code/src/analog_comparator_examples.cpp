#define F_CPU 8000000

#include "analog_comparator.h"
#include "input_capture.h"

using namespace alibvr;

// [analog_comparator_battery]
// Compares PIN_ADC2 with 1.1 V.  With two resistors (10 kOhm to the battery, 4.7 kOhm to
// GND) this is a battery with 3.4 V.
typedef analog_comparator::Comparator<{
  .positive = analog_comparator::Positive::V1_1,
  .negative = PIN_ADC2()
}> Battery;

bool is_battery_empty() { return Battery::is_higher(); }
// [analog_comparator_battery]

// [analog_comparator_capture]
// Measures the frequency of a small signal at PIN_AIN0.  PIN_AIN1 is its average.
typedef analog_comparator::Comparator<{.trigger_input_capture = true}> Signal;
typedef input_capture::InputCapture<{.noise_canceler = true}> Frequency;
ALIBVR_INPUT_CAPTURE(Frequency);

void start_measurement() {
  Frequency::init();
  Signal::init();
}
// [analog_comparator_capture]

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  for (;;) {
    Battery::init();
    PIN_C1::PORT = is_battery_empty();
    start_measurement();
    while (Frequency::frequency().value_or(0) < 1000);
  }
}
ALIBVR_IRQS();
