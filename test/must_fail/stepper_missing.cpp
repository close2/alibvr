// EXPECT: alibvr_no_irq_task_registered_for_vector_7
#include "stepper.h"
using namespace alibvr::stepper;
int main() { Motors<{}, StepDirection<{.step = PIN_D4(), .direction = PIN_D5()}>>::init(); }
ALIBVR_IRQS();
