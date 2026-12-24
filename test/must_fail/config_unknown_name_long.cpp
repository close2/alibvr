// EXPECT: 'alibvr::adc::Config' has no non-static data member named 'inptu'
#include "adc.h"
using namespace alibvr::adc;
int main() { Adc<Config{.inptu = PIN_ADC0()}>::init(); }
