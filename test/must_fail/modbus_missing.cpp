// EXPECT: alibvr_no_irq_task_registered_for_vector_18
#include "modbus.h"
int main() { alibvr::modbus::Slave<{}>::init(); }
ALIBVR_IRQS();
