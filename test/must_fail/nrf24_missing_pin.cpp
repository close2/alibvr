// EXPECT: Set the pins .ce and .select
#include "nrf24.h"
using namespace alibvr::nrf24;
int main() { Radio<{.ce = PIN_B0()}>::init(); }
