// EXPECT: alibvr_no_irq_task_registered_for_vector_5
#include "pulse_uart.h"
using namespace alibvr::pulse_uart;
int main() { Rx<PIN_D3, RxConfig{.rx_buffer = 4}>::init(); }
ALIBVR_IRQS();
