// EXPECT: alibvr_no_irq_task_registered_for_vector_5
#include "sonar.h"
using namespace alibvr::sonar;
int main() { Sonar<{.trigger = PIN_B1(), .echo = PIN_D3()}>::init(); }
ALIBVR_IRQS();
