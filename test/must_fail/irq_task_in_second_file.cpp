// FILES: irq_task_in_second_file.inc
// EXPECT: line 3 of irq_task_in_second_file.inc must be above ALIBVR_IRQS\(\)
#include "irqs.h"
int main() {}
ALIBVR_IRQS();
