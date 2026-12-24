// EXPECT: ALIBVR_IRQ_TASK_in_line_7_must_be_above_ALIBVR_IRQS
#include "irqs.h"
int main() { sei(); for (;;); }
ALIBVR_IRQ_TASK(INT0, [] { PORTB = 1; });
ALIBVR_IRQS();

ALIBVR_IRQ_TASK(INT1, [] { PORTB = 2; });
