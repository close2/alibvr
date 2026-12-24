// DEVICES: ds18b20
#include "check.h"
#include "ds18b20.h"

using namespace alibvr;
using namespace alibvr::ds18b20;

typedef Sensors<onewire::Bus<PIN_C2, {.parasite_power = true}>, Resolution::Bits10> S;
typedef Sensors<onewire::Bus<PIN_C2, {.internal_pull_up = true, .parasite_power = true}>, Resolution::Bits9> Weak;

// The sensor checks if it gets enough power.
int main() {
  check::begin();
  puts("DS18B20 PARASITE");
  puts("DS18B20 C2 28 01 02 03 04 05 06 = 0148");
  S::init();
  check::equal("start", S::start() == Result::Ok, true);
  check::equal("not finished", S::read().has_value(), false);
  while (!S::is_finished());
  puts("DS18B20 MEASUREMENTS 1");
  check::equal("20.5", S::read().value_or(Temperature{}).sixteenths, 0x0148);
  Weak::init();
  check::equal("start", Weak::start() == Result::Ok, true);
  while (!Weak::is_finished());
  check::equal("20.5 again", Weak::read().value_or(Temperature{}).sixteenths, 0x0148);
  check::end();
}
ALIBVR_IRQS();
