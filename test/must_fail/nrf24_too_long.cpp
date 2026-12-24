// EXPECT: This is longer than payload_size
#include "nrf24.h"
using namespace alibvr::nrf24;
int main() {
  typedef Radio<{.ce = PIN_B0(), .select = PIN_B1(), .payload_size = 2}> R;
  return R::send(1, uint32_t(1)) == Result::Ok;
}
