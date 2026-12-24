// Tests the functions of simulator.h, which all devices use.
#include "check.h"
#include "ports.h"
#include "spi.h"
#include "twi.h"

using namespace alibvr;
typedef spi::Device<PIN_B1> Spi1;
typedef spi::Device<PIN_B2> Spi2;
typedef twi::Master<{.frequency = F_CPU / 100}> Bus;
typedef twi::Device<Bus, 0x20> Twi;

template <uint32_t us>
void wait() { __builtin_avr_delay_cycles(us * (F_CPU / 1000000)); }

int main() {
  check::begin();
  puts("CONNECT");
  check::equal("pull up", PIN_D4::PIN, true);
  // Printing needs about 100 us per character: first measure, then print.
  PIN_D4::DDR = 1;
  wait<500>();
  const bool low = !PIN_D4::PIN;
  PIN_D4::DDR = 0;
  wait<50>();
  const bool released = PIN_D4::PIN;
  PIN_D5::PORT = 1;  // another pin of the same port
  wait<200>();
  const bool answer = !PIN_D4::PIN;
  PIN_D5::PORT = 0;
  const bool still_low = !PIN_D4::PIN;
  wait<400>();
  check::equal("low", low, true);
  check::equal("released", released, true);
  check::equal("answer", answer, true);
  check::equal("not changed by other pins", still_low, true);
  check::equal("end of the answer", PIN_D4::PIN, true);

  Spi1::init();
  Spi2::init();
  check::equal("spi 1", Spi1::select().transfer(0x33), 0x11);
  check::equal("spi 2", Spi2::select().transfer(0x44), 0x22);
  check::equal("spi 1 again", Spi1::select().transfer(), 0x33);
  puts("SELECTIONS 2");

  Bus::init();
  check::equal("twi write", Twi::write_register<uint16_t>(1, 0x1234) == twi::Result::Ok, true);
  check::equal("twi read", Twi::read_register<uint16_t>(1).value_or(0), 0x1234);
  check::equal("twi nack", Twi::write_register(0x90, 1) == twi::Result::Nack, true);
  check::equal("twi eeprom", Bus::is_present(0x50), true);
  check::equal("twi nobody", Bus::is_present(0x21), false);
  check::end();
}
