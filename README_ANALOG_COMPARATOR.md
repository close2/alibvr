# Analog comparator

Compares two voltages, and executes a function if one gets higher than the other:

<!-- snippet: doc/code/src/example_analog_comparator.cpp analog_comparator_ex -->
```C++
using namespace alibvr;

typedef PIN_C1 Motor;

void turn_motor_off() { Motor::PORT = 0; }

// Compares the current of a motor (a voltage at PIN_AIN0) with a potentiometer (PIN_AIN1).
typedef analog_comparator::Comparator<{
  .edge = analog_comparator::Edge::Rising,
  .task = turn_motor_off
}> Overcurrent;
ALIBVR_ANALOG_COMPARATOR(Overcurrent);

int main() {
  Overcurrent::init();
  Motor::PORT = !Overcurrent::is_higher();
  Motor::DDR = ports::DataDirection::Output;
  for (;;);
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The comparator is always active and reacts within 1 µs.  If you need the voltage and not
only "higher" or "lower", use the [adc](README_ADC.md).

`is_higher()` returns if the positive voltage is higher than the negative one.  It doesn't
need a task, and without a task there is nothing to register.


## Settings

<!-- snippet: src/analog_comparator.h analog_comparator_enums analog_comparator_config -->
```C++
enum class Positive : uint8_t {
  /// @brief PIN_AIN0 (6, D6)
  Ain0,
  /// @brief The internal reference voltage (1.0 - 1.2 V).
  V1_1
};

/// @brief When the task is executed.  The values are written to ACIS1 and ACIS0.
enum class Edge : uint8_t {
  Both = 0,
  /// @brief The positive voltage gets lower than the negative one.
  Falling = 2,
  /// @brief The positive voltage gets higher than the negative one.
  Rising = 3
};
// ...
struct Config {
  Positive positive = Positive::Ain0;
  /// @brief PIN_AIN1() (7, D7), or PIN_ADC0() - PIN_ADC5().  The adc must be turned off
  /// for the PIN_ADC*.
  alibvr::ports::AnyPin negative = PIN_AIN1();

  Edge edge = Edge::Both;
  /// @brief Executed in the irq handler.
  Task task = nullptr;

  /// @brief The comparator replaces PIN_ICP1.  See input_capture.h
  bool trigger_input_capture = false;
};
```
<!-- end snippet -->

* Both pins become analog inputs.  Reading `PIN` returns 0, until you call `turn_off()`.
* `PIN_ADC0()` - `PIN_ADC5()` use the multiplexer of the adc.  `init()` therefore turns
  the adc off.  If you use both, call `init()` again after `Adc::turn_off()`.
* If both voltages are nearly the same, noise causes many irqs.  A resistor (about 1 MOhm)
  between the positive input and an output, which you set to `is_higher()`, helps.

<!-- snippet: doc/code/src/analog_comparator_examples.cpp analog_comparator_battery -->
```C++
// Compares PIN_ADC2 with 1.1 V.  With two resistors (10 kOhm to the battery, 4.7 kOhm to
// GND) this is a battery with 3.4 V.
typedef analog_comparator::Comparator<{
  .positive = analog_comparator::Positive::V1_1,
  .negative = PIN_ADC2()
}> Battery;

bool is_battery_empty() { return Battery::is_higher(); }
```
<!-- end snippet -->


## Input capture

The comparator can replace `PIN_ICP1` for [input capture](README_INPUT_CAPTURE.md):

<!-- snippet: doc/code/src/analog_comparator_examples.cpp analog_comparator_capture -->
```C++
// Measures the frequency of a small signal at PIN_AIN0.  PIN_AIN1 is its average.
typedef analog_comparator::Comparator<{.trigger_input_capture = true}> Signal;
typedef input_capture::InputCapture<{.noise_canceler = true}> Frequency;
ALIBVR_INPUT_CAPTURE(Frequency);

void start_measurement() {
  Frequency::init();
  Signal::init();
}
```
<!-- end snippet -->


## What was tested?

All inputs and edges, and the length of a pulse with input capture, in the simulator.
Nothing has been tested on a real avr yet.
