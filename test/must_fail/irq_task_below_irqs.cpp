// EXPECT: line 7 of irq_task_below_irqs.cpp must be above ALIBVR_IRQS\(\)
#include "irqs.h"
int main() { sei(); for (;;); }
ALIBVR_IRQ_TASK(INT0, [] { PORTB = 1; });
ALIBVR_IRQS();

ALIBVR_IRQ_TASK(INT1, [] { PORTB = 2; });
