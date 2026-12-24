#include "ports.h"

using namespace alibvr::ports;

int main(void) {
  
  // [ports_assignment]
  // Set the DDR bit on different pins.  The last pin is bit 0:
  //   assign bit        6       5       4           3       2       1       0
  set_pins<IOReg::DDRx, PIN_B1, PIN_D2, PIN_UNUSED, PIN_D4, PIN_D5, PIN_D3, PIN_D7>(0b1101000);

  uint8_t x1 = get_pins<IOReg::DDRx,
                        PIN_B1, PIN_D2, PIN_UNUSED, PIN_D4, PIN_D5, PIN_D3, PIN_D7>();
  // Returns 0b1101000 if called after the previous set_pins.
  // Unused pins are read as 0.

  // Specify which bit should be assigned to which pin:
  set_bits<IOReg::DDRx,
           Bit<PIN_D7, 0>, // extract bit 0 and assign to PIN_D7
           Bit<PIN_D3, 1>, // extract bit 1 and assign to PIN_D3
           Bit<PIN_B1, 6>,
           Bit<PIN_D2, 5>,
           Bit<PIN_D4, 3>,
           Bit<PIN_D5, 2>>(0b1101000);
  // Equivalent to previous set_pins instruction.

  // Specify which bit in returned value is which pin:
  uint8_t x2 = get_bits<IOReg::DDRx,
                        Bit<PIN_D7, 0>,
                        Bit<PIN_D3, 1>,
                        Bit<PIN_B1, 6>,
                        Bit<PIN_D2, 5>,
                        Bit<PIN_D4, 3>,
                        Bit<PIN_D5, 2>>();
  // Equivalent to previous get_pins instruction.

  // Toggle PIN_D3 and PIN_D1.  PIN_B1 and PIN_D2 are not modified.
  set_pins<IOReg::PINx, PIN_B1, PIN_D3, PIN_D2, PIN_D1>(0b0101);
  // [ports_assignment]
  
  if (x1 == 0) x1 = x2;
  for (;;);
  return 0;
}
