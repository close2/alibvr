// EXPECT: could not convert .* to 'alibvr::adc::Config'
#include "adc.h"
int main() { alibvr::adc::Adc<{.inptu = PIN_ADC0()}>::init(); }
