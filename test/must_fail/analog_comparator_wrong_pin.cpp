// EXPECT: The negative input must be PIN_AIN1\(\) or PIN_ADC0\(\) - PIN_ADC5\(\)
#include "analog_comparator.h"
int main() { alibvr::analog_comparator::Comparator<{.negative = PIN_D4()}>::init(); }
