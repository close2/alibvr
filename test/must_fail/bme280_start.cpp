// EXPECT: constraints not satisfied|no matching function
#include "bme280.h"
int main() {
  (void) alibvr::bme280::Sensor<alibvr::twi::Master<>, {.mode = alibvr::bme280::Mode::Normal}>::start();
}
