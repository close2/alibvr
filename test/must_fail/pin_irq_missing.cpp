// EXPECT: alibvr_no_irq_task_registered_for_vector_4
#include "pin_irqs.h"
int main() { alibvr::pin_irqs::Change<[] {}, PIN_C0>::enable(); }
