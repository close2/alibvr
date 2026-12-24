// EXPECT: ignoring return value|ignoring returned value
#include "ds18b20.h"
using namespace alibvr;
int main() { ds18b20::Sensors<onewire::Bus<PIN_D4>>::start(); }
ALIBVR_IRQS();
