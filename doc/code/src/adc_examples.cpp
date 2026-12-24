#define F_CPU 8000000

#include "adc.h"
#include "irqs.h"
#include "ports.h"

using namespace alibvr::adc;

// [adc_task1]
void f(uint16_t result) {
  PIN_B4::PORT = result > 0x0F;
}

typedef Adc<{
  .ref = Ref::V1_1,
  .input = PIN_ADC5(),
  .mode = Mode::FreeRunning,
  .task = f
}> AdcWTask;
ALIBVR_ADC(AdcWTask);
// [adc_task1]



void f2(uint16_t result) {
  PIN_B5::PORT = result > 0x0F;
}

typedef Adc<{.ref = Ref::V1_1, .task = f}> MyAdc;
ALIBVR_ADC(MyAdc);

typedef Adc<{.ref = Ref::V1_1, .task = f2}> MyAdc2;
ALIBVR_ADC(MyAdc2);

// [adc_noise_red1]
// use the default nullptr (do_nothing) irq-task
typedef Adc<{.ref = Ref::V1_1}> NoiseRedAdc;
ALIBVR_ADC(NoiseRedAdc);
// [adc_noise_red1]


int main() {
  PIN_B4::DDR = alibvr::ports::DataDirection::Output;
  PIN_B5::DDR = alibvr::ports::DataDirection::Output;
  
  uint8_t adc3;
  uint8_t adc4;
  // [adc_2_inputs1]
  typedef Adc<{.ref = Ref::V1_1}> Adc1_1;
  Adc1_1::init<PIN_ADC3>();
  adc3 = Adc1_1::adc_8bit();
  Adc1_1::init<PIN_ADC4>();
  adc4 = Adc1_1::adc_8bit();
  // [adc_2_inputs1]
  // [adc_override]
  Adc1_1::init<{.ref = Ref::AVcc, .input = PIN_ADC4()}>();
  // [adc_override]
  // Use variables to avoid warnings.
  if (adc3 == adc4) PIN_B4::PORT = 1;
  
  // [adc_2_inputs2]
  typedef Adc<{.ref = Ref::V1_1, .input = PIN_ADC3()}> AdcAdc3;
  typedef Adc<{.ref = Ref::V1_1, .input = PIN_ADC4()}> AdcAdc4;
  AdcAdc3::init();
  adc3 = AdcAdc3::adc_8bit();
  AdcAdc4::init();
  adc4 = AdcAdc4::adc_8bit();
  // [adc_2_inputs2]
  
  // [adc_shared]
  AdcAdc3::init();
  AdcAdc4::init();
  // !!! THIS WON'T WORK !!!
  // AdcAdc3::adc_8bit() will use PIN_ADC4 as input!
  // AdcAdc4::init() switched the adc subsystem to input PIN_ADC4.
  adc3 = AdcAdc3::adc_8bit();
  adc4 = AdcAdc4::adc_8bit();
  // [adc_shared]
  
  
  // [adc_sync]
  MyAdc::init<PIN_ADC0>();
  uint8_t adc1 = MyAdc::adc_8bit();
  
  MyAdc2::init<PIN_ADC1>();
  uint16_t adc2 = MyAdc2::adc_10bit();
  // [adc_sync]
  
  // [adc_noise_red2]
  // in main():
  NoiseRedAdc::init<PIN_ADC3>();
  uint16_t adcNoiseRed = NoiseRedAdc::adc_10bit<Wait::Sleep>();
  // [adc_noise_red2]
  
  // Use variables to avoid warnings.
  if (adc1 == adc2) PIN_ADC3::DDR = 1;
  if (adcNoiseRed == 0x0F) PIN_ADC3::PORT = 1;
  
  // [adc_background]
  MyAdc::init<PIN_ADC0>();
  MyAdc::start_adc_8bit();
  while (!MyAdc::is_adc_finished()) { /* do some other stuff */ }
  adc1 = MyAdc::get_adc_8bit_result();
  // [adc_background]
  
  // Use variables to avoid warnings.
  if (adc1 == adc2) PIN_ADC3::DDR = 1;
  
  // [adc_task2]
  // in main():
  AdcWTask::init();
  sei();
  AdcWTask::start_adc_8bit();
  // [adc_task2]
  
  for(;;);
}


// [register_irqs]
ALIBVR_IRQS();
// [register_irqs]
