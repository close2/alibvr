// EXPECT: alibvr_no_irq_task_registered_for_vector_24
#include "twi.h"
int main() { alibvr::twi::Slave<alibvr::twi::SlaveConfig{.address = 0x42}>::init(); }
