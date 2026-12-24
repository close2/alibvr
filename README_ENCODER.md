# Rotary encoders

A knob which can be turned in both directions without end:

<!-- snippet: doc/code/src/example_encoder.cpp encoder_ex -->
```C++
using namespace alibvr;

// The middle contact is connected with GND.
typedef encoder::Encoder<{.a = PIN_D4(), .b = PIN_D5(), .min = 0, .max = 25}> Knob;
ALIBVR_ENCODER(Knob);

typedef timers::Timer<2, {
  .mode = timers::Mode::FastPwm,
  .output_a = timers::Output::NonInverting  // PIN_OC2A
}> Lamp;

int main() {
  Knob::init();
  Lamp::init();
  for (;;) Lamp::A::set(Knob::position() * 10);
}
ALIBVR_IRQS();
```
<!-- end snippet -->

Connect the contacts A and B with any two pins, and the middle one with GND.  If it
counts in the wrong direction set `.reverse = true`.

* `position()` is the number of clicks.  It starts with 0, and never leaves the range
  from `min` to `max`.  `set_position(value)` changes it.
* `clicks()` returns the clicks since the last call, for instance -2.  It doesn't care
  about `min` and `max`.

The pins are read by an irq handler ([pin change irq](README_PIN_IRQS.md#change)):
nothing is lost while your program is busy.


## Settings

Only list those you want to change, in this order:

<!-- snippet: src/encoder.h encoder_config -->
```C++
struct Config {
  AnyPin a;
  AnyPin b;

  /// @brief How often the contacts change between two positions, in which the
  /// knob rests: 4, 2 or 1.  4 is the most common value.
  uint8_t steps_per_click = 4;
  /// @brief Change the direction.  The same as exchanging a and b.
  bool reverse = false;
  /// @brief Disable them if there are external ones.
  bool internal_pull_up = true;

  /// @brief The position never leaves this range.
  int16_t min = std::numeric_limits<int16_t>::min();
  int16_t max = std::numeric_limits<int16_t>::max();
  /// @brief Continue with min after max, instead of stopping there.
  bool wrap = false;

  /// @brief Executed in the irq handler for every click, even if the position has
  /// already reached min or max.  The argument is 1 or -1.
  void (*on_click)(int8_t direction) = nullptr;
};
```
<!-- end snippet -->

The contacts change several times for every click you can feel.  If you have to turn the
knob by two clicks until the position changes, use `.steps_per_click = 2`.  If the
position changes by 2 with every click, use 4.

With `wrap` the first value follows after the last one:

<!-- snippet: doc/code/src/encoder_examples.cpp encoder_menu -->
```C++
// 0 follows after 11.
typedef encoder::Encoder<{.a = PIN_C0(), .b = PIN_C1(), .max = 11, .wrap = true}> Month;
```
<!-- end snippet -->

`on_click` is executed in the irq handler, and must be short:

<!-- snippet: doc/code/src/encoder_examples.cpp encoder_on_click -->
```C++
typedef encoder::Encoder<{
  .a = PIN_B0(), .b = PIN_B1(),
  .on_click = [](int8_t direction) { PIN_B5::PORT = direction == 1; }
}> Direction;
```
<!-- end snippet -->


## With push button

Many encoders have a button, which has its own two contacts.  Use
[buttons.h](README_BUTTONS.md) for it:

<!-- snippet: doc/code/src/encoder_examples.cpp encoder_button -->
```C++
volatile uint8_t frequency = 88;

// The push button of the encoder changes the size of the steps.
typedef buttons::Button<PIN_D2, {}> Button;
typedef encoder::Encoder<{.a = PIN_D3(), .b = PIN_D4(), .steps_per_click = 2}> Tuner;
ALIBVR_BUTTONS(Button);
ALIBVR_ENCODER(Tuner);

void tune(uint8_t) {
  if (const int8_t clicks = Tuner::clicks()) {
    frequency = frequency + clicks * (Button::is_pressed() ? 10 : 1);
    Serial::print(frequency, " MHz\r\n");
  }
}
ALIBVR_TASK(tune);
```
<!-- end snippet -->


## Contacts bounce

Every change of a contact consists of many short pulses.  This isn't a problem:  only
one of the two contacts changes at the same time, and every wrong step is followed by a
step back.  A click is only counted when the knob rests again, i.e. if both contacts are
open.  (With `.steps_per_click = 2` also if both are closed.)

The irq handler is executed for every pulse.  If this is too much for your program add
a 10 nF capacitor between every contact and GND.

If irqs are disabled for so long, that more than one step is missed, a click might be
lost or wrong.  The next ones are correct again.


## What was tested?

Encoders with 4 and 2 steps per click were simulated: contacts which bounce for half of
the time, pulses which are too short for the irq handler, clicks which are not completed,
and missed steps.  Nothing has been tested on a real avr yet.
