// EXPECT: alibvr_no_irq_task_registered_for_vector_7
#include "timers.h"
using namespace alibvr::timers;
int main() { Timer<2, Config{.mode = Mode::Ctc, .task_a = [] {}}>::init(); }
ALIBVR_IRQS();
