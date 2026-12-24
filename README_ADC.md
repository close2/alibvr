# Analog to digital conversion

The adc subsystem is abstracted through the `Adc` class.

The settings (input, reference voltage, mode,...) are the template argument of
the `Adc` class.

Calling the static method `init()` will set the subsystem.  It is possible to
override the settings of the class when calling `init()`.


## Doxygen documentation

The Adc subsystem is documented in the:
[namespace adc](http://close2.github.io/alibvr/doxygen/html/namespacealibvr_1_1adc.html)


## Settings

When doing adc you have to specify

* an input
* a reference voltage
* a mode

They are set by name, in the order of this struct.  Everything you don't write has the
default value:

<!-- snippet: src/adc.h adc_config -->
```C++
struct Config {
  Ref ref = Ref::AVcc;
  /// @brief PIN_ADC0() - PIN_ADC5() or something from the namespace Input.
  AnyInput input = {};
  Mode mode = Mode::SingleConversion;
  /// @brief Executed in the irq handler, after every conversion.
  Task task = nullptr;
  GlobalIrq global_irq = GlobalIrq::Auto;
};
```
<!-- end snippet -->

For instance: `Adc<{.ref = Ref::V1_1, .input = PIN_ADC5()}>`.  Don't forget the
parentheses behind the name of the pin.


## Input selection

In addition to input pins (see `PIN_ADC*` `typedef`s in
[README_PORTS.md](README_PORTS.md) `Input::Temperature`, `Input::V1_1`
and `Input::Gnd` are allowed inputs.

The [analog comparator](README_ANALOG_COMPARATOR.md) turns the adc off, if it uses one of
the `PIN_ADC*`.

If you want to choose the input later, don't set it, and use
`init<PIN_ADC3>()`.


## Reference voltages

Possible references are defined in:
<!-- snippet: src/adc.h adc_refs -->
```C++
enum class Ref {
  ARef = 0b00,
  AVcc = 0b01,
  V1_1 = 0b11
};
```
<!-- end snippet -->


## ADC modes

Possible modes are defined in:
<!-- snippet: src/adc.h adc_modes -->
```C++
enum class Mode {
  SingleConversion   = 0xFF,
  FreeRunning        = 0b000,
  TriggerAnalogComp  = 0b001,
  TriggerInt0        = 0b010,
  TriggerTimer0CompA = 0b011,
  TriggerTimer0OvF   = 0b100,
  TriggerTimer1CompB = 0b101,
  TriggerTimer1OvF   = 0b110,
  TriggerTimer1Capt  = 0b111
};
```
<!-- end snippet -->

In `SingleConversion` your program starts every conversion.  `FreeRunning` starts the next one as
soon as the previous has finished.  All others start one whenever the flag of this irq is set:
`TriggerInt0` for instance at an edge of `PIN_INT0`.  The flag must be cleared before the next
one, either by the irq handler or by your program.  See the
[doxygen doc](http://close2.github.io/alibvr/doxygen/html/namespacealibvr_1_1adc.html).


## Synchronous conversions

`adc_8bit()` or `adc_10bit()` by default start a conversion and
busywait for the conversion to finish.

<!-- snippet: doc/code/src/adc_examples.cpp adc_sync -->
```C++
MyAdc::init<PIN_ADC0>();
uint8_t adc1 = MyAdc::adc_8bit();

MyAdc2::init<PIN_ADC1>();
uint16_t adc2 = MyAdc2::adc_10bit();
```
<!-- end snippet -->

`adc_8bit<Wait::Sleep>()` and `adc_10bit<Wait::Sleep>()` will put the cpu into idle
sleep, which reduces noise and improves conversion results.

You have to register an ADC-irq handler if you want to use noise
reduction.  (The default handler would reset the cpu and `adc_*bit()`
must enable irqs, so that the cpu leaves sleep mode after a
conversion.)

<!-- snippet: doc/code/src/adc_examples.cpp adc_noise_red1 adc_noise_red2 register_irqs -->
```C++
// use the default nullptr (do_nothing) irq-task
typedef Adc<{.ref = Ref::V1_1}> NoiseRedAdc;
ALIBVR_ADC(NoiseRedAdc);
// ...
// in main():
NoiseRedAdc::init<PIN_ADC3>();
uint16_t adcNoiseRed = NoiseRedAdc::adc_10bit<Wait::Sleep>();
// ...
ALIBVR_IRQS();
```
<!-- end snippet -->

Your program will not link if you don't register a handler.  The error
contains `alibvr_no_irq_task_registered_for_vector_21`.


## Background conversions

While the adc-subsystem performs a conversion the cpu is free to do
other stuff.

Everything mentioned in the previous synchronous section applies to
the background conversions as well.

To start a conversion simply call `start_adc_*bit()`.  To find out if
the conversion is still running, use `is_adc_finished()`.

`busy_wait_adc_finished()` will loop until `is_adc_finished()` returns
true.

`get_adc_*bit_result()` will return the result.

<!-- snippet: doc/code/src/adc_examples.cpp adc_background -->
```C++
MyAdc::init<PIN_ADC0>();
MyAdc::start_adc_8bit();
while (!MyAdc::is_adc_finished()) { /* do some other stuff */ }
adc1 = MyAdc::get_adc_8bit_result();
```
<!-- end snippet -->


## Adc Tasks and Adc Irq handler

If `.task` is set, `init()` will enable the Adc irq and the task will be
called every time an Adc irq is raised (i.e. every time a conversion
finishes).

`init()` will enable the global irq flag if there is a task!
This behaviour can be changed with `.global_irq`.

The task is a function (or a lambda without captures) with a
`uint16_t` result as argument.  Even if you only use 8bit
conversions compiler optimizations should generate (near) optimal code.

The irq handler must be registered with `ALIBVR_ADC`, and all irq handlers
are generated by `ALIBVR_IRQS`:

<!-- snippet: doc/code/src/adc_examples.cpp adc_task1 adc_task2 register_irqs -->
```C++
void f(uint16_t result) {
  PIN_B4::PORT = result > 0x0F;
}

typedef Adc<{
  .ref = Ref::V1_1,
  .input = PIN_ADC5(),
  .mode = Mode::FreeRunning,
  .task = f
}> AdcWTask;
ALIBVR_ADC(AdcWTask);
// ...
// in main():
AdcWTask::init();
sei();
AdcWTask::start_adc_8bit();
// ...
ALIBVR_IRQS();
```
<!-- end snippet -->


## Switching between different inputs or reference voltages

To use a different input, call `init()` with the pin: `init<PIN_ADC3>()`.

The reference voltage and `.global_irq` can be overridden as well.  They have
the same names as the settings of the class.  Everything you don't write has the value
of the class:

<!-- snippet: doc/code/src/adc_examples.cpp adc_override -->
```C++
Adc1_1::init<{.ref = Ref::AVcc, .input = PIN_ADC4()}>();
```
<!-- end snippet -->

The mode can't be changed.  Use another Adc class with different settings, which is also
possible for inputs.  Remember however, that the adc subsystem is shared.

Here one class (`typedef`) is used to sample two inputs.
<!-- snippet: doc/code/src/adc_examples.cpp adc_2_inputs1 -->
```C++
typedef Adc<{.ref = Ref::V1_1}> Adc1_1;
Adc1_1::init<PIN_ADC3>();
adc3 = Adc1_1::adc_8bit();
Adc1_1::init<PIN_ADC4>();
adc4 = Adc1_1::adc_8bit();
```
<!-- end snippet -->

The same result using two classes:
<!-- snippet: doc/code/src/adc_examples.cpp adc_2_inputs2 -->
```C++
typedef Adc<{.ref = Ref::V1_1, .input = PIN_ADC3()}> AdcAdc3;
typedef Adc<{.ref = Ref::V1_1, .input = PIN_ADC4()}> AdcAdc4;
AdcAdc3::init();
adc3 = AdcAdc3::adc_8bit();
AdcAdc4::init();
adc4 = AdcAdc4::adc_8bit();
```
<!-- end snippet -->

Remember, the subsystem is shared:
<!-- snippet: doc/code/src/adc_examples.cpp adc_shared -->
```C++
AdcAdc3::init();
AdcAdc4::init();
// !!! THIS WON'T WORK !!!
// AdcAdc3::adc_8bit() will use PIN_ADC4 as input!
// AdcAdc4::init() switched the adc subsystem to input PIN_ADC4.
adc3 = AdcAdc3::adc_8bit();
adc4 = AdcAdc4::adc_8bit();
```
<!-- end snippet -->

It is possible to register multiple tasks, but _all_ tasks will
be executed instead of only the one where the conversion was started!


## Saving power

`turn_off()` turns the adc off, `init()` on again.  This is necessary if your program uses
[`ALIBVR_SLEEP_IF_IDLE`](README_TASKS.md#sleeping): entering the sleep mode would start a
conversion, which is why the avr doesn't sleep while the adc is turned on.


## What was tested?

Results with 8 and 10 bits, both ways to wait, tasks, and all settings, with voltages created by
the simulator.  Triggers are not simulated: only their registers were compared with the
datasheet.  Nothing has been tested on a real avr yet.
