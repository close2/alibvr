// EXPECT: timeout_us is too short
#include "twi.h"
int main() { alibvr::twi::Master<{.frequency = 10000, .timeout_us = 1000}>::init(); }
