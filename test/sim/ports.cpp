#include "check.h"
#include "ports.h"

using namespace alibvr::ports;

int main() {
  check::begin();
  DDRB = 0xFF; DDRC = 0xFF; DDRD = 0xFE;

  PORTD = 0;
  set_pins<IOReg::PORTx, PIN_D7, PIN_D6, PIN_D5, PIN_D4>(0xF);
  check::equal("nibble to D7..D4", PORTD, 0xF0);
  set_pins<IOReg::PORTx, PIN_D4, PIN_D5, PIN_D6, PIN_D7>(0b0001);
  check::equal("reversed pins", PORTD, 0x80);

  PORTB = 0b11110101;
  set_bits<IOReg::PORTx, Bit<PIN_B3, 1>>(0b10);
  check::equal("bit 1 to B3, others unchanged", PORTB, 0b11111101);

  PORTB = 0; PORTC = 0; PORTD = 0;
  set_pins<IOReg::PORTx, PIN_B1, PIN_D2, PIN_UNUSED, PIN_C4, PIN_D5>(0b11011);
  check::equal("3 ports: B", PORTB, 0b10);
  check::equal("3 ports: C", PORTC, 0b10000);
  check::equal("3 ports: D", PORTD, 0b100100);
  uint8_t pins = get_pins<IOReg::PORTx, PIN_B1, PIN_D2, PIN_UNUSED, PIN_C4, PIN_D5>();
  check::equal("get_pins is the inverse", pins, 0b11011);

  // every value must survive a round trip
  bool same = true;
  for (uint16_t i = 0; i < 256; i++) {
    set_pins<IOReg::PORTx, PIN_D2, PIN_B7, PIN_C0, PIN_D7, PIN_B0, PIN_C5, PIN_D3, PIN_B4>(i);
    uint8_t v = get_pins<IOReg::PORTx, PIN_D2, PIN_B7, PIN_C0, PIN_D7, PIN_B0, PIN_C5, PIN_D3, PIN_B4>();
    if (v != i) same = false;
  }
  check::equal("round trip of all values", same, true);

  PORTD = 0xA0;
  set_pins<IOReg::PINx, PIN_D5, PIN_D4>(0b01);
  check::equal("PINx only toggles requested pins", PORTD, 0xB0);
  PIN_D5::toggle();
  check::equal("toggle() only toggles one pin", PORTD, 0x90);
  PIN_D4::PIN = 0;
  check::equal("PIN = 0 does nothing", PORTD, 0x90);

  PIN_C5::PORT = 1;
  asm volatile("nop\n\tnop");
  check::equal("PIN is 1 if high", PIN_C5::PIN, 1);
  check::equal("PIN == 1", PIN_C5::PIN == 1, true);
  PIN_C5::PORT = 0;
  asm volatile("nop\n\tnop");
  check::equal("PIN is 0 if low", PIN_C5::PIN, 0);

  PIN_B1::PORT = 1; PIN_B2::PORT = 0;
  PIN_B2::PORT = PIN_B1::PORT;
  check::equal("copy from pin to pin", bool(PORTB & _BV(2)), true);

  PIN_B1::setToInput(PullUp::On);
  check::equal("setToInput DDR", PIN_B1::DDR == DataDirection::In, true);
  check::equal("setToInput PORT", PIN_B1::getPullUp() == PullUp::On, true);
  check::end();
}
