// EXPECT: is not a member of|has no member
#include "spi.h"
int main() { alibvr::spi::Device<PIN_C0>::transfer(1); }
