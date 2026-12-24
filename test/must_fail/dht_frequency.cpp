// EXPECT: The DHT22 needs at least 1 MHz
#undef F_CPU
#define F_CPU 500000UL
#include "dht.h"
int main() { alibvr::dht::Sensor<PIN_D4>::init(); }
