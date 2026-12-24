// EXPECT: only V1_1 gives meaningful results
#include "adc.h"
int main() { alibvr::adc::Adc<>::init<alibvr::adc::Input::Temperature>(); }
