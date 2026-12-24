#include "check.h"
#include "input_capture.h"

using namespace alibvr;
using namespace alibvr::input_capture;

uint32_t last_time, shortest, longest;
uint16_t events;
bool last_is_rising;

void on_event(Event event) {
  const uint32_t duration = event.time - last_time;
  last_time = event.time;
  last_is_rising = event.is_rising;
  if (events++ == 0) return;
  if (duration < shortest) shortest = duration;
  if (duration > longest) longest = duration;
}

typedef InputCapture<{.measure = Measure::PeriodAndPulse, .timeout_us = 200000}> Both;
typedef InputCapture<{.timeout_us = 200000, .task = on_event}> Period;
typedef InputCapture<{
  .measure = Measure::Pulse, .edge = Edge::Falling, .prescale = ClockSelect::Clock8,
  .timeout_us = 100000, .pull_up = ports::PullUp::On, .task = on_event
}> LowPulse;

// Three classes with one timer are only possible in a test.
struct Active {
  static inline uint8_t number = 0;
  static constexpr irqs::Irqs irqs = Both::irqs;
  static void handle(irqs::Irq irq) {
    if (number == 0) Both::handle(irq);
    else if (number == 1) Period::handle(irq);
    else LowPulse::handle(irq);
  }
};
ALIBVR_INPUT_CAPTURE(Active);

// Compile time results
constexpr uint32_t mhz = F_CPU / 1000000;
static_assert(Both::us_to_units<1500>() == 1500 * mhz && LowPulse::us_to_units<1000>() == 125 * mhz);
static_assert(Both::to_us(1500 * mhz + mhz - 1) == 1500 && LowPulse::to_us(125 * mhz) == 1000);
static_assert(Both::to_us(0xFFFFFFFF) == 0xFFFFFFFF / mhz);

template <uint32_t us>
void wait() { __builtin_avr_delay_cycles(us * mhz); }

// The simulator changes pins only between two instructions.
bool is_near(uint32_t value, uint32_t expected) {
  return value + 8 >= expected && value <= expected + 8;
}

void start_events() {
  cli();
  events = 0;
  shortest = 0xFFFFFFFF;
  longest = 0;
  sei();
}

int main() {
  check::begin();
  Both::init();
  check::equal("no signal", Both::period() || Both::pulse() || Both::frequency(), false);

  puts("SIGNAL B0 500 1500 10");
  wait<4000>();
  check::equal("period", is_near(Both::period().value_or(0), 2000 * mhz), true);
  check::equal("pulse", is_near(Both::pulse().value_or(0), 500 * mhz), true);
  wait<3000>();
  check::equal("frequency", Both::frequency().value_or(0), 500);
  wait<100000>();
  check::equal("not gone", Both::period().has_value(), true);
  Both::clear();
  check::equal("clear", Both::period() || Both::pulse(), false);

  // The time without signal is longer than the timeout, and not a period
  puts("SIGNAL B0 500 1500 1");
  wait<230000>();
  puts("SIGNAL B0 30000 1500 1");
  wait<32000>();
  check::equal("no period after a timeout", Both::period().has_value(), false);
  check::equal("but a pulse", is_near(Both::pulse().value_or(0), 30000 * mhz), true);
  wait<220000>();
  check::equal("signal is gone", Both::pulse().has_value(), false);

  // Longer than the timer counts (4 - 65 ms)
  puts("SIGNAL B0 70000 80000 2");
  wait<280000>();
  check::equal("slow period", is_near(Both::period().value_or(0), 150000 * mhz), true);
  check::equal("slow pulse", is_near(Both::pulse().value_or(0), 70000 * mhz), true);

  // The irq handler needs more time than those pulses.
  Both::clear();
  puts("SIGNAL B0 500 500 3");
  wait<4000>();
  puts("GLITCH B0 6 300");
  wait<4000>();
  check::equal("a short pulse is ignored", is_near(Both::pulse().value_or(0), 500 * mhz), true);
  puts("GLITCH B0 2000 6");
  wait<20000>();
  const uint32_t pulse = Both::pulse().value_or(0);
  check::equal("a short pause", is_near(pulse, 2000), true);

  // Irqs are disabled most of the time: overflows and edges happen together.
  Both::turn_off();
  check::equal("turned off", Both::pulse().has_value() || TIMSK1, false);
  Active::number = 1;
  start_events();
  Period::init();
  puts("SIGNAL B0 1000 4003 200");
  while (events < 200) {
    cli();
    wait<1900>();
    sei();
    wait<10>();
  }
  const uint32_t since_last_event = Period::now() - last_time;
  check::equal("shortest period", is_near(shortest, 5003 * mhz), true);
  check::equal("longest period", is_near(longest, 5003 * mhz), true);
  check::equal("only rising edges", last_is_rising, true);
  check::equal("now", since_last_event < 2000 * mhz, true);

  Period::turn_off();
  Active::number = 2;
  LowPulse::init();
  check::equal("pull up", PIN_ICP1::PORT, true);
  puts("SIGNAL B0 100 4000 1");
  wait<10000>();
  start_events();
  puts("SIGNAL B0 800 4000 4");
  wait<17500>();
  check::equal("low pulse", is_near(LowPulse::pulse().value_or(0), 500 * mhz), true);
  check::equal("both edges have a task", events >= 6, true);
  check::equal("high time", is_near(shortest, 100 * mhz), true);
  LowPulse::turn_off();
  InputCapture<{.noise_canceler = true}>::init();
  check::equal("noise canceler", TCCR1B, _BV(ICNC1) | _BV(ICES1) | _BV(CS10));
  check::end();
}
ALIBVR_IRQS();
