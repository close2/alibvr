// EXPECT: must be different pins
#include "sonar.h"
using namespace alibvr::sonar;
int main() { Sonar<{.trigger = PIN_B1(), .echo = PIN_B1()}>::init(); }
ALIBVR_IRQS();
