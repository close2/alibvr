// EXPECT: 1-Wire needs at least 1 MHz
#undef F_CPU
#define F_CPU 500000UL
#include "onewire.h"
int main() { alibvr::onewire::Bus<PIN_D4>::init(); }
