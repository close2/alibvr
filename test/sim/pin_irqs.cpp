#include "check.h"
#include "pin_irqs.h"

using namespace alibvr;
using namespace alibvr::pin_irqs;

volatile uint8_t falling, both, changes;
typedef External<PIN_INT0, Edge::Falling, [] { falling = falling + 1; }> Falling;
typedef External<PIN_INT1, Edge::Both, [] { both = both + 1; }> Both;
typedef Change<[] { changes = changes + 1; }, PIN_B1, PIN_D4, PIN_C0> Changes;
ALIBVR_PIN_IRQ(Falling);
ALIBVR_PIN_IRQ(Both);
volatile uint8_t rising;
typedef External<PIN_INT0, Edge::Rising, [] { rising = rising + 1; }> Rising;
ALIBVR_PIN_IRQ(Rising);  // INT0 is only used by one of them at the same time.
ALIBVR_PIN_IRQ(Changes);

static_assert(Changes::irqs == irqs::Irq::IRQ_PCINT0 && Changes::irqs == irqs::Irq::IRQ_PCINT1 &&
              Changes::irqs == irqs::Irq::IRQ_PCINT2);
static_assert(!(Change<[] {}, PIN_B1, PIN_B2>::irqs == irqs::Irq::IRQ_PCINT1));

void wait() { for (uint16_t i = 0; i < 20000; i++) asm volatile(""); }
void pin(const char* command) { puts(command); wait(); }

int main() {
  EICRA = 0xF;  // simavr never stops irqs which have started with Edge::Low
  check::begin();
  pin("PIN D2 1");
  pin("PIN D3 1");
  pin("PIN D2 0");
  Falling::enable();
  Both::enable();
  check::equal("EICRA", EICRA, 0b01'10);
  wait();
  check::equal("changes before enable are ignored", falling + both, 0);
  pin("PIN D2 1");
  check::equal("rising isn't falling", falling, 0);
  pin("PIN D2 0");
  check::equal("falling", falling, 1);
  pin("PIN D3 0");
  pin("PIN D3 1");
  check::equal("both", both, 2);
  Falling::disable();
  pin("PIN D2 1");
  pin("PIN D2 0");
  check::equal("disabled", falling, 1);

  Rising::enable();
  check::equal("EICRA: rising", EICRA & 0b11, 0b11);
  rising = 0;
  pin("PIN D2 1");
  check::equal("rising", rising, 1);
  pin("PIN D2 0");
  check::equal("falling isn't rising", rising, 1);
  Rising::disable();
  EICRA = 0b01'10;

  Changes::enable();
  check::equal("masks", PCMSK0 == 0b10 && PCMSK1 == 1 && PCMSK2 == 0b10000 && PCICR == 0b111, true);
  pin("PIN B1 1");
  pin("PIN D4 1");
  pin("PIN C0 1");
  check::equal("one irq for every port", changes, 3);
  pin("PIN B2 1");
  check::equal("other pins are ignored", changes, 3);
  pin("PIN B1 0");
  check::equal("falling edges as well", changes, 4);
  Changes::disable();
  pin("PIN B1 1");
  check::equal("disabled changes", changes, 4);
  check::end();
}
ALIBVR_IRQS();
