// EXPECT: The highest one is F_CPU / 16
#include "twi.h"
int main() { alibvr::twi::Master<{.frequency = 600000}>::init(); }
