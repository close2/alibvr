// EXPECT: With 250 kbit/s the acknowledgement needs up to 500 us
#include "nrf24.h"
using namespace alibvr::nrf24;
int main() {
  Radio<{.ce = PIN_B0(), .select = PIN_B1(), .data_rate = DataRate::Kbit250, .retry_delay_us = 250}>::init();
}
