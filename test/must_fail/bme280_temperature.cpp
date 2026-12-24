// EXPECT: The temperature is needed to calculate the other values
#include "bme280.h"
int main() {
  (void) alibvr::bme280::Sensor<alibvr::twi::Master<>, {.temperature = alibvr::bme280::Oversampling::Off}>::init();
}
