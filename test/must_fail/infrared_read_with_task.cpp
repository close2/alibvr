// EXPECT: no matching function|constraints not satisfied
#include "infrared.h"
using namespace alibvr::infrared;
typedef Receiver<PIN_D4, {.task = [](Code) {}}> R;
ALIBVR_INFRARED(R);
int main() { (void) R::read(); }
ALIBVR_IRQS();
