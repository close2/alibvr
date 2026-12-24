// EXPECT: alibvr_no_irq_task_registered_for_vector_11
#include "servo.h"
int main() { alibvr::servo::Servos<alibvr::servo::Config{}, PIN_B0>::init(); }
