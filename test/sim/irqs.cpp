// More than one .cpp file (see irqs_second_file.inc) and no name clashes with
// <time.h> (which has a function clock()) and the C++ standard library.
#include <time.h>
#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include "check.h"
#include "tasks.h"
#include "power.h"
#include "ports.h"

uint8_t first, second;
alibvr::irqs::Irq irq;
void one() { first = 1; }
void two(alibvr::irqs::Irq i) { second = first + 1; irq = i; }
ALIBVR_IRQ_TASK(INT0, one);
ALIBVR_IRQ_TASK(INT0, two);
ALIBVR_IRQ_TASK(INT1, [] { first = 100; });

uint16_t clock_of_second_file();

int main() {
  check::begin();
  alibvr::ports::set_pins<alibvr::ports::IOReg::DDRx, PIN_D2>(1);
  EICRA = _BV(ISC00);  // any change
  EIMSK = _BV(INT0);
  PIN_D2::PORT = 1;    // an output pin triggers the irq as well
  asm volatile("nop\n\tnop\n\tnop\n\tnop");
  check::equal("first irq task", first, 1);
  check::equal("second irq task of the same irq", second, 2);
  check::equal("irq argument", uint8_t(irq), INT0_vect_num);
  while (alibvr::clock::now<uint16_t>() < 600);
  check::equal("both files use the same clock",
               uint16_t(clock_of_second_file() - alibvr::clock::now<uint16_t>() + 20) < 40, true);
  check::end();
}
ALIBVR_IRQS();
