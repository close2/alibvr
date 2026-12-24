// EXPECT: The same pin is used more than once
#include "ports.h"
int main() { alibvr::ports::set_pins<alibvr::ports::IOReg::PORTx, PIN_B1, PIN_B1>(1); }
