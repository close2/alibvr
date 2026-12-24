// EXPECT: External irqs are only possible with PIN_INT0 and PIN_INT1
#include "pin_irqs.h"
int main() {
  using namespace alibvr::pin_irqs;
  External<PIN_B0, Edge::Falling, [] {}>::enable();
}
