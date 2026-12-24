// EXPECT: Use a longer pause_ms
#include "sonar.h"
using namespace alibvr::sonar;
int main() { Sonar<{.trigger = PIN_B1(), .echo = PIN_D3(), .pause_ms = 30}>::init(); }
ALIBVR_IRQS();
