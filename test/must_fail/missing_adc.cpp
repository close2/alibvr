// EXPECT: alibvr_no_irq_task_registered_for_vector_21
#include "adc.h"
void f(uint16_t) {}
int main() { alibvr::adc::Adc<alibvr::adc::Ref::AVcc, PIN_ADC0, alibvr::adc::Mode::SingleConversion, f>::init(); }
ALIBVR_IRQS();
