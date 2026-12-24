// EXPECT: alibvr_no_irq_task_registered_for_vector_23
#include "analog_comparator.h"
void f() {}
int main() { alibvr::analog_comparator::Comparator<{.task = f}>::init(); }
