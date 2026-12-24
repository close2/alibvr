// EXPECT: alibvr_no_irq_task_registered_for_vector_5
#include "infrared.h"
int main() { alibvr::infrared::Receiver<PIN_D4>::init(); }
ALIBVR_IRQS();
