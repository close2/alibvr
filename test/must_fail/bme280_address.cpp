// EXPECT: The address must be 0x76 or 0x77
#include "bme280.h"
int main() { (void) alibvr::bme280::Sensor<alibvr::twi::Master<>, {.address = 0xEC}>::init(); }
