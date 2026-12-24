#define F_CPU 8000000

#include "input_capture.h"

using namespace alibvr;
using input_capture::Measure;
using input_capture::Edge;
using input_capture::Event;

volatile uint32_t last_duration;

// [input_capture_duty_cycle]
typedef input_capture::InputCapture<{.measure = Measure::PeriodAndPulse}> Pwm;

// 0 - 100
std::optional<uint8_t> duty_cycle() {
  const auto period = Pwm::period();
  const auto pulse = Pwm::pulse();
  // In between the signal might have changed.
  if (!period || !pulse || *pulse > *period) return {};
  return *pulse * 100 / *period;
}
// [input_capture_duty_cycle]

// [input_capture_task]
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
// [input_capture_task]

// [input_capture_wait]
// The length of the next low pulse in us.
uint16_t next_pulse() {
  typedef input_capture::InputCapture<{.measure = Measure::Pulse, .edge = Edge::Falling}> Pulse;
  Pulse::clear();
  for (uint16_t i = 0; i < 10000; i++) {
    if (const auto pulse = Pulse::pulse()) return Pulse::to_us(*pulse);
  }
  return 0;  // There was none
}
// [input_capture_wait]

struct Example {
  static constexpr irqs::Irqs irqs = Pwm::irqs;
  static void handle(irqs::Irq irq) {
    Pwm::handle(irq);
    Edges::handle(irq);
  }
};
ALIBVR_INPUT_CAPTURE(Example);

int main() {
  Pwm::init();
  for (;;) {
    if (duty_cycle().value_or(0) > 50) PIN_D4::toggle();
    if (next_pulse() > 100) Edges::init();
  }
}
ALIBVR_IRQS();
