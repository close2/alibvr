// EXPECT: config.parasite_power
#include "onewire.h"
int main() { alibvr::onewire::Bus<PIN_D4>::power(); }
