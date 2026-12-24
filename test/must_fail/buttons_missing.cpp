// EXPECT: ALIBVR_BUTTONS_is_missing_for_port_2_bit_3
#include "buttons.h"
using namespace alibvr::buttons;
typedef Button<PIN_D2> A;
typedef Button<PIN_D3> B;
ALIBVR_BUTTONS(A);
int main() {
  A::init();
  B::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
