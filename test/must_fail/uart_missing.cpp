// EXPECT: alibvr_no_irq_task_registered_for_vector_18
#include "uart.h"
int main() { alibvr::uart::Uart<alibvr::uart::Config{.rx_buffer = 4}>::init(); }
