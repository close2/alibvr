# Input capture

Measures frequencies and pulses at `PIN_ICP1` (8, B0) with `Timer1`:

<!-- snippet: doc/code/src/example_input_capture.cpp input_capture_ex -->
```C++
using namespace alibvr;

// The signal of a fan: two pulses per rotation.
typedef input_capture::InputCapture<{
  .noise_canceler = true,
  .pull_up = ports::PullUp::On
}> Fan;  // PIN_ICP1
ALIBVR_INPUT_CAPTURE(Fan);

typedef uart::Uart<{}> Serial;

uint32_t print_speed(uint32_t) {
  if (const auto frequency = Fan::frequency()) {
    Serial::print(*frequency * 60 / 2, " rpm\r\n");
  } else {
    Serial::print("stopped\r\n");
  }
  return clock::ms_to_units<1000>();
}
ALIBVR_TASK(print_speed);

int main() {
  Fan::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The hardware stores the value of the counter when the input changes.  The result
doesn't get worse if the avr is currently executing another irq handler.  With the
default settings the resolution is one cycle of F_CPU.


## Settings

<!-- snippet: src/input_capture.h input_capture_enums input_capture_config -->
```C++
enum class Measure : uint8_t {
  /// @brief The time between two equal edges.
  Period,
  /// @brief The time from Config::edge until the opposite edge.
  Pulse,
  /// @brief Both.  For instance to calculate the duty cycle of a pwm signal.
  PeriodAndPulse
};

enum class Edge : uint8_t {
  Falling = 0,  // Pulses are low
  Rising = 1    // Pulses are high
};
// ...
struct Config {
  Measure measure = Measure::Period;
  Edge edge = Edge::Rising;

  /// @brief 1, 8, 64, 256 or 1024.  1 has the best resolution.
  ClockSelect prescale = ClockSelect::Clock1;

  /// @brief If there is no edge for this time, the signal is gone.  Must be longer than
  /// the longest time you want to measure.
  uint32_t timeout_us = 1000000;

  /// @brief Ignores changes which are shorter than 4 cycles of F_CPU.
  bool noise_canceler = false;
  alibvr::ports::PullUp pull_up = alibvr::ports::PullUp::Off;

  /// @brief Executed in the irq handler for every edge which is needed for the
  /// measurement.
  void (*task)(Event) = nullptr;
};
```
<!-- end snippet -->

`Timer1` can't be used for anything else.  This includes servos, and pwm on pins 9 and
10.


## Results

* `period()` is the time between two edges, `frequency()` the same in Hz.
* `pulse()` is the length of the last pulse.
* `clear()` forgets everything.  Use it to wait for the next measurement.

All of them return a `std::optional`, which is empty if nothing has been measured yet,
or if the signal is gone: there was no edge for `timeout_us`.

Times are in units of `prescale / F_CPU`.  `to_us(units)` converts them to µs, and
`us_to_units<us>()` is the other direction, calculated at compile time.

<!-- snippet: doc/code/src/input_capture_examples.cpp input_capture_duty_cycle -->
```C++
typedef input_capture::InputCapture<{.measure = Measure::PeriodAndPulse}> Pwm;

// 0 - 100
std::optional<uint8_t> duty_cycle() {
  const auto period = Pwm::period();
  const auto pulse = Pwm::pulse();
  // In between the signal might have changed.
  if (!period || !pulse || *pulse > *period) return {};
  return *pulse * 100 / *period;
}
```
<!-- end snippet -->

<!-- snippet: doc/code/src/input_capture_examples.cpp input_capture_wait -->
```C++
// The length of the next low pulse in us.
uint16_t next_pulse() {
  typedef input_capture::InputCapture<{.measure = Measure::Pulse, .edge = Edge::Falling}> Pulse;
  Pulse::clear();
  for (uint16_t i = 0; i < 10000; i++) {
    if (const auto pulse = Pulse::pulse()) return Pulse::to_us(*pulse);
  }
  return 0;  // There was none
}
```
<!-- end snippet -->


## Every edge

A task is executed in the irq handler for every edge.  Use `Measure::Period` if one kind
of edge is enough:

<!-- snippet: doc/code/src/input_capture_examples.cpp input_capture_task -->
```C++
void on_edge(Event event) {
  static uint32_t last = 0;
  last_duration = event.time - last;
  last = event.time;
}

typedef input_capture::InputCapture<{
  .measure = Measure::Pulse,  // Both edges are necessary
  .prescale = input_capture::ClockSelect::Clock8,
  .task = on_edge
}> Edges;
```
<!-- end snippet -->

<!-- snippet: src/input_capture.h input_capture_event -->
```C++
struct Event {
  /// @brief When it has happened, in units.  Overflows, but the difference between two
  /// times is still correct.
  uint32_t time;
  bool is_rising;
};
```
<!-- end snippet -->


## Limits

* The hardware only waits for one kind of edge.  To measure a pulse the irq handler has to
  switch to the other one, which takes about 120 cycles (15 µs at 8 MHz).  Shorter pulses
  are ignored.  They don't cause wrong results.
* Other irq handlers, and code which disables irqs, make this time longer.
* The time between two edges of the same kind must also be long enough for the irq
  handler.  Otherwise edges are missed, and the period is too long.
* Irqs must not be disabled for longer than 65536 units.  With `Clock1` this is 4 ms at
  16 MHz.
* The avr can only see signals with full voltage.  For small ones, use the
  [analog comparator](README_ANALOG_COMPARATOR.md#input-capture) instead of the pin.


## What was tested?

Periods and pulses of a simulated signal, from 120 cycles to 150 ms, also while irqs are
disabled most of the time.  The noise canceler doesn't exist in the simulator.  Nothing
has been tested on a real avr yet.
