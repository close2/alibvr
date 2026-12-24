#include "check.h"
#include "shift_register.h"

using namespace alibvr;
using namespace alibvr::shift_register;

typedef Outputs<{.latch = PIN_B1(), .count = 3, .output_enable = PIN_D7(), .initial = 0x81}> Out;
static_assert(Out::count == 24);
typedef spi::Device<PIN_C0> Other;

int main() {
  check::begin();
  puts("HC595 B1 3 D7");
  Other::init();
  Out::init();
  puts("HC595 = 81 81 81");
  puts("HC595 LATCHED 1");
  check::equal("initial value", Out::get(0) && !Out::get(1) && Out::get(23), true);

  Out::write<0>(0x01);
  Out::write<1>(0x02);
  Out::write<2>(0x80);
  puts("HC595 = 01 02 80");
  puts("HC595 LATCHED 3");
  const uint8_t bytes[] = {0x12, 0x34, 0x56};
  Out::write(bytes);
  puts("HC595 = 12 34 56");
  puts("HC595 LATCHED 1");

  Out::Pin<0>::PORT = 1;
  puts("HC595 = 13 34 56");
  Out::Pin<9>::PORT = true;
  Out::Pin<23>::toggle();
  puts("HC595 = 13 36 D6");
  check::equal("read", Out::Pin<9>::PORT && !Out::Pin<8>::PORT, true);
  Out::Pin<8>::PORT = Out::Pin<9>::PORT;
  Out::Pin<23>::toggle();
  Out::Pin<9>::PORT = 0;
  puts("HC595 = 13 35 56");
  puts("HC595 LATCHED 6");

  Out::set(7, true);
  Out::set(16, true);
  Out::set(1, false);
  Out::set(24, true);  // doesn't exist
  puts("HC595 = 91 35 57");
  puts("HC595 LATCHED 3");
  check::equal("get", Out::get(7) && !Out::get(1) && !Out::get(24), true);
  {
    const auto hold = Out::hold();
    Out::Pin<0>::PORT = 0;
    Out::write<1>(0);
    {
      const auto another = Out::hold();
      Out::set(23, true);
    }
    puts("HC595 = 91 35 57");
  }
  puts("HC595 = 90 00 D7");
  puts("HC595 LATCHED 1");

  // Data for other devices moves through the chips, but isn't visible.
  Other::select().transfer(0xFF);
  puts("HC595 = 90 00 D7");
  puts("HC595 LATCHED 0");
  Out::turn_off();
  puts("HC595 OFF");
  Out::Pin<8>::PORT = 1;
  Out::turn_on();
  puts("HC595 = 90 01 D7");
  check::end();
}
