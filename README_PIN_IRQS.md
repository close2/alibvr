# Pin irqs

Execute a function as soon as an input changes:

<!-- snippet: doc/code/src/example_pin_irq.cpp pin_irq_ex -->
```C++
using namespace alibvr;
using namespace alibvr::pin_irqs;

volatile uint16_t pulses = 0;
void count() { pulses = pulses + 1; }

typedef External<PIN_INT0, Edge::Rising, count> Counter;
ALIBVR_PIN_IRQ(Counter);

int main() {
  PIN_INT0::setToInput(ports::PullUp::Off);
  Counter::enable();
  for (;;) {
    // ...
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

Don't use this for buttons, because they bounce.  See
[README_BUTTONS](README_BUTTONS.md).

There are two kinds of irqs:

|           | `External`          | `Change`                            |
| --------- | ------------------- | ----------------------------------- |
| Pins      | `PIN_INT0` (2), `PIN_INT1` (3) | all                      |
| Condition | see below           | every change                        |
| Irqs      | one for every pin   | one for every port (B, C and D)     |
| Wakes from [power down](README_WATCHDOG.md) | only `Edge::Low` | yes  |


## External

<!-- snippet: src/pin_irqs.h pin_irq_edges -->
```C++
enum class Edge : uint8_t {
  /// @brief The irq handler is executed again and again while the pin is low.
  Low = 0,
  Both = 1,
  Falling = 2,
  Rising = 3
};
```
<!-- end snippet -->

## Change

Any number of pins.  The irq handler has to find out what has changed.  (This is only an
example.  [encoder.h](README_ENCODER.md) is better for rotary encoders.)

<!-- snippet: doc/code/src/pin_irq_examples.cpp pin_irq_change -->
```C++
// The position of a rotary encoder, which is connected to C0 and C1.
volatile int8_t position = 0;

void on_change() {
  static uint8_t previous = 0;
  const uint8_t now = ports::get_pins<ports::IOReg::PINx, PIN_C1, PIN_C0>();
  // The order is 0, 1, 3, 2.  In the other direction 0, 2, 3, 1.
  static constexpr int8_t steps[4][4] = {
    { 0,  1, -1,  0},
    {-1,  0,  0,  1},
    { 1,  0,  0, -1},
    { 0, -1,  1,  0}
  };
  position = position + steps[previous][now];
  previous = now;
}

typedef pin_irqs::Change<on_change, PIN_C0, PIN_C1> Encoder;
ALIBVR_PIN_IRQ(Encoder);
```
<!-- end snippet -->


## Rules

* `enable()` doesn't configure the pin.
* Changes before `enable()` are ignored.
* Variables which are used by the irq handler and your program must be
  `volatile`.  Reading something bigger than one byte needs an `ATOMIC_BLOCK`.
* Two `Change` classes on the same port share the irq: both functions are
  executed.


## What was tested?

`External` and `Change` are tested in the simulator, except for `Edge::Low` and
`Edge::Rising`.  Nothing has been tested on a real avr yet.
