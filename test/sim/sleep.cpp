#include "check.h"
#include "tasks.h"

// Tests ALIBVR_SLEEP_IF_IDLE.
using namespace alibvr::clock;

ALIBVR_SLEEP_IF_IDLE();

uint8_t runs;
uint16_t passes, longest_delay;
uint32_t due;

uint32_t every_50ms(uint32_t now) {
  if (runs++) {
    const uint16_t delay = now - due;
    if (delay > longest_delay) longest_delay = delay;
  }
  due = now + ms_to_units<50>();
  return ms_to_units<50>();
}
ALIBVR_TASK(every_50ms);

void count_passes(uint8_t) { passes++; }
ALIBVR_TASK(count_passes);

// Timer1 creates an irq at an arbitrary time.  The void task must see it
// immediately, and not after the next overflow of Timer0.
volatile bool irq_flag;
volatile uint16_t irq_time;
uint8_t irqs_handled;
uint16_t longest_reaction;
void on_timer1() {
  if (!irq_flag) irq_time = now<uint16_t>();  // Keep the first one if it was missed.
  irq_flag = true;
}
ALIBVR_IRQ_TASK(TIMER1_COMPA, on_timer1);

void second_half(uint8_t) {
  if (!irq_flag) return;
  // Not the argument:  the irq might occur after it has been read.
  const uint16_t now = Clock;
  irq_flag = false;
  irqs_handled++;
  const uint16_t reaction = now - irq_time;
  if (reaction > longest_reaction) longest_reaction = reaction;
}
ALIBVR_TASK(second_half);

// Irqs often occur in here:  after second_half and before sleeping.
void slow(uint16_t now) { while (!duration_passed(now, 20u)); }
ALIBVR_TASK(slow);

int main() {
  check::begin();
  const uint32_t start = Clock;
  while (!duration_passed(start, ms_to_units<520>())) ALIBVR_EXEC_TASKS();
  check::equal("every 50 ms", runs, 11);
  check::equal("wakes up precisely", longest_delay <= 30, true);
  // One pass for every overflow, and one for every executed task
  const uint16_t overflows = ms_to_units<520>() / 256;
  check::equal("sleeps", passes <= overflows + 2 * 11 + 3, true);
  check::equal("but not longer than an overflow", passes >= overflows - 1, true);

  // An odd period:  the irqs occur in all possible places.
  OCR1A = 9973;
  TCNT1 = 0;
  TCCR1B = _BV(WGM12) | _BV(CS10);
  TIMSK1 = _BV(OCIE1A);
  while (irqs_handled < 250) ALIBVR_EXEC_TASKS();
  TIMSK1 = 0;
  printf("longest reaction %u, delay %u\n", longest_reaction, longest_delay);
  check::equal("no irq is missed", longest_reaction <= 60, true);

  // Never sleeps if irqs are disabled, because it would never wake up.
  cli();
  ALIBVR_EXEC_TASKS();
  check::equal("irqs are still disabled", SREG & _BV(SREG_I), 0);
  sei();
  check::end();
}
ALIBVR_IRQS();
