// EXPECT: Set the pins .trigger and .echo
#include "sonar.h"
using namespace alibvr::sonar;
int main() { Sonar<{.trigger = PIN_B1()}>::init(); }
ALIBVR_IRQS();
