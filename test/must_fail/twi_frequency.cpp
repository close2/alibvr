// EXPECT: The highest one is F_CPU / 16
#include "twi.h"
int main() { alibvr::twi::Master<alibvr::twi::Config{.frequency = 600000}>::init(); }
