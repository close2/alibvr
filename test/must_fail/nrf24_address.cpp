// EXPECT: The address doesn't fit into address_width
#include "nrf24.h"
using namespace alibvr::nrf24;
int main() { Radio<{.ce = PIN_B0(), .select = PIN_B1(), .address = 0x01020304, .address_width = 3}>::init(); }
