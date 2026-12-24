// EXPECT: ignoring returned value
#include "nrf24.h"
using namespace alibvr::nrf24;
int main() { Radio<{.ce = PIN_B0(), .select = PIN_B1()}>::send(1, uint32_t(1)); }
