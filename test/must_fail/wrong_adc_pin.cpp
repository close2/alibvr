// EXPECT: Only ADC0-ADC5
#include "adc.h"
int main() { alibvr::adc::Adc<alibvr::adc::Ref::AVcc, PIN_B1>::init(); }
