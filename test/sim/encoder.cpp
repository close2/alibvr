#include "check.h"
#include "encoder.h"

using namespace alibvr;
using namespace alibvr::encoder;

int8_t sum;
uint8_t calls;
typedef Encoder<{.a = PIN_C0(), .b = PIN_D4(),  // two different ports
                 .on_click = [](int8_t d) { sum += d; calls++; }}> Four;
typedef Encoder<{.a = PIN_B2(), .b = PIN_B1(), .steps_per_click = 2, .reverse = true,
                 .min = -2, .max = 3, .wrap = true}> Two;
// The same contacts as Two, with other settings.
typedef Encoder<{.a = PIN_B1(), .b = PIN_B2(), .steps_per_click = 1, .min = 5, .max = 7}> One;
ALIBVR_ENCODER(Four);
ALIBVR_ENCODER(Two);
ALIBVR_ENCODER(One);

static_assert(Four::irqs == irqs::Irq::IRQ_PCINT1 && Four::irqs == irqs::Irq::IRQ_PCINT2 &&
              !(Four::irqs == irqs::Irq::IRQ_PCINT0));

void wait_ms(uint16_t ms) { while (ms--) __builtin_avr_delay_cycles(F_CPU / 1000); }

int main() {
  check::begin();
  puts("ENCODER 0 C0 D4 4");
  puts("ENCODER 1 B1 B2 2");
  Four::init();
  Two::init();
  One::init();
  check::equal("pull ups", PIN_C0::PORT && PIN_D4::PORT && PIN_B1::PORT && PIN_B2::PORT, true);
  check::equal("start", Four::position() == 0 && Two::position() == 0 && One::position() == 5, true);

  // Without bouncing contacts
  puts("TURN 0 3 1500 0 0");
  wait_ms(25);
  check::equal("3 clicks", Four::position(), 3);
  check::equal("clicks()", Four::clicks(), 3);
  check::equal("clicks() again", Four::clicks(), 0);
  puts("TURN 0 -5 1500 0 0");
  wait_ms(40);
  check::equal("backwards", Four::position() == -2 && Four::clicks() == -5, true);
  check::equal("on_click", sum == -2 && calls == 8, true);

  // All pulses can be seen by the irq handler
  puts("TURN 0 20 4000 2000 400");
  wait_ms(350);
  check::equal("bouncing", Four::position(), 18);
  check::equal("bouncing: only 20 clicks", calls, 28);
  puts("TURN 0 -20 4000 2000 400");
  wait_ms(350);
  check::equal("bouncing backwards", Four::position() == -2 && calls == 48, true);

  // Some pulses are too short
  puts("TURN 0 40 3000 1500 3");
  wait_ms(500);
  check::equal("short pulses", Four::position() == 38 && calls == 88, true);

  puts("NUDGE 0 2 3000 500 300");
  wait_ms(20);
  puts("NUDGE 0 -3 3000 500 300");
  wait_ms(30);
  check::equal("not a complete click", Four::position() == 38 && calls == 88, true);

  // Both contacts seem to change at the same time, because irqs are disabled.
  puts("TURN 0 1 3000 0 0");
  wait_ms(1);
  cli();
  wait_ms(6);  // two of the steps
  sei();
  wait_ms(10);
  check::equal("one click with missed steps", Four::position() == 39 && calls == 89, true);
  puts("TURN 0 2 3000 0 0");
  wait_ms(30);
  check::equal("still correct", Four::position(), 41);

  Four::set_position(-300);
  check::equal("set_position", Four::position(), int16_t(-300));
  puts("PIN C1 1");  // another pin of the port
  puts("PIN C1 0");
  check::equal("other pins", Four::position(), int16_t(-300));

  // Limits.  Two has the reverse direction of One.
  puts("TURN 1 1 3000 1000 300");  // 2 steps
  wait_ms(15);
  check::equal("reverse", Two::position(), 1);
  check::equal("1 step per click", One::position(), 7);
  puts("TURN 1 1 3000 1000 300");
  wait_ms(15);
  check::equal("stops at max", One::position(), 7);
  check::equal("clicks() ignores max", One::clicks(), 4);
  puts("TURN 1 2 3000 1000 300");
  wait_ms(25);
  check::equal("wraps after max", Two::position(), -2);
  puts("TURN 1 -1 3000 1000 300");
  wait_ms(15);
  check::equal("wraps after min", Two::position(), 3);
  check::equal("max immediately decreases", One::position(), 5);
  Two::set_position(100);
  check::equal("set_position is limited", Two::position(), 3);

  Four::turn_off();
  puts("TURN 0 1 1000 0 0");
  wait_ms(10);
  check::equal("turned off", Four::position(), int16_t(-300));
  check::end();
}
ALIBVR_IRQS();
