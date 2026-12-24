// EXPECT: alibvr_no_irq_task_registered_for_vector_10
#include "input_capture.h"
int main() { alibvr::input_capture::InputCapture<>::init(); }
ALIBVR_IRQS();
