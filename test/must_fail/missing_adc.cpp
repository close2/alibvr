// EXPECT: alibvr_no_irq_task_registered_for_vector_21
#include "adc.h"
void f(uint16_t) {}
int main() { alibvr::adc::Adc<{.input = PIN_ADC0(), .task = f}>::init(); }
ALIBVR_IRQS();
