// EXPECT: Without auto_ack a payload_size is necessary
#include "nrf24.h"
using namespace alibvr::nrf24;
int main() { Radio<{.ce = PIN_B0(), .select = PIN_B1(), .auto_ack = false}>::init(); }
