// EXPECT: Only ADC0-ADC5
#include "adc.h"
int main() { alibvr::adc::Adc<{.input = PIN_B1()}>::init(); }
