// EXPECT: Without .address nothing can be received
#include "nrf24.h"
using namespace alibvr::nrf24;
int main() { Radio<{.ce = PIN_B0(), .select = PIN_B1()}>::listen(); }
