// EXPECT: alibvr_no_irq_task_registered_for_vector_4
#include "encoder.h"
int main() { alibvr::encoder::Encoder<{.a = PIN_C0(), .b = PIN_C1()}>::init(); }
ALIBVR_IRQS();
