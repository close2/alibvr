// EXPECT: alibvr_no_irq_task_registered_for_vector_17
#include "spi.h"
int main() { alibvr::spi::Slave<{.rx_buffer = 4}>::init(); }
