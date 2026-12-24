#define F_CPU 8000000
#include "ports.h"
#include "irqs.h"
#include "adc.h"

// [adc_ex]
typedef PIN_C2 Led;
typedef PIN_ADC0 AnalogIn;

// Only one byte is pushed onto the stack because of the uint8_t cast.
void f(uint16_t result) {
  Led::PORT = ((uint8_t)result) > 0x0F;
}

typedef alibvr::adc::Adc<{
  .ref = alibvr::adc::Ref::V1_1,
  .input = AnalogIn(),
  .mode = alibvr::adc::Mode::FreeRunning,
  .task = f
}> MyAdc;
ALIBVR_ADC(MyAdc);

int main(void) {
  Led::DDR = alibvr::ports::DataDirection::Output;   // Put Led pin into output mode.
  Led::PORT = 1;  // Set Led pin output to high. (I.e. turn it on.)
  
  MyAdc::init();
  MyAdc::start_adc_8bit();
// [adc_ex]
  
  
  for (;;);
  return 0;
}
ALIBVR_IRQS();
