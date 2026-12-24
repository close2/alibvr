#include "check.h"
#include "adc.h"

using namespace alibvr::adc;

uint8_t volatile conversions;
void count(uint16_t) { conversions = conversions + 1; }

typedef Adc<{.ref = Ref::V1_1, .input = PIN_ADC3(), .mode = Mode::FreeRunning, .task = count}> FreeRunning;
ALIBVR_ADC(FreeRunning);

typedef Adc<{.ref = Ref::V1_1, .input = PIN_ADC3(), .mode = Mode::TriggerTimer1OvF}> Trigger;
typedef Adc<{.input = PIN_ADC1()}> Sync;
typedef Adc<{.input = PIN_ADC1(), .global_irq = GlobalIrq::TurnOff}> WithoutIrqs;

ISR(TIMER1_COMPA_vect) {}

bool is_near(uint16_t value, uint16_t expected) {
  return value >= expected - 1 && value <= expected + 1;
}

int main() {
  check::begin();
  FreeRunning::init();
  check::equal("free running: ADATE", bool(ADCSRA & _BV(ADATE)), true);
  check::equal("free running: ADIE", bool(ADCSRA & _BV(ADIE)), true);
  check::equal("free running: ADTS", ADCSRB & 7, 0);
  FreeRunning::start_adc_8bit();
  uint32_t timeout = 0;
  while (conversions < 5 && ++timeout < 200000);
  check::equal("free running: restarts automatically", conversions >= 5, true);

  Trigger::init();
  check::equal("trigger: ADATE", bool(ADCSRA & _BV(ADATE)), true);
  check::equal("trigger: ADTS", ADCSRB & 7, 0b110);
  check::equal("trigger: ref and input of the class", ADMUX, _BV(REFS1) | _BV(REFS0) | 3);
  FreeRunning::init();
  check::equal("back to free running: ADTS", ADCSRB & 7, 0);

  Sync::init();
  check::equal("single conversion: no ADATE", bool(ADCSRA & _BV(ADATE)), false);
  check::equal("single conversion: ADMUX", ADMUX, _BV(REFS0) | 1);
  Sync::init<{.ref = Ref::ARef, .input = PIN_ADC4()}>();
  check::equal("other ref and input: ADMUX", ADMUX, 4);
  Sync::init<Input::Gnd>();
  check::equal("other input: ADMUX", ADMUX, _BV(REFS0) | 15);
  Sync::init();
  check::equal("settings of the class: ADMUX", ADMUX, _BV(REFS0) | 1);
  Sync::adc_10bit();
  check::equal("single conversion: finished", Sync::is_adc_finished(), true);

  // 5 V are 1024 and 256
  puts("VOLTAGE 1 3000");
  puts("VOLTAGE 4 1000");
  check::equal("10 bit", is_near(Sync::adc_10bit(), 614), true);
  check::equal("8 bit", is_near(Sync::adc_8bit(), 153), true);
  Sync::init<PIN_ADC4>();
  check::equal("other input", is_near(Sync::adc_10bit(), 205), true);
  Sync::start_adc_8bit();
  check::equal("not finished", Sync::is_adc_finished(), false);
  while (!Sync::is_adc_finished());
  check::equal("8 bit in the background", is_near(Sync::get_adc_8bit_result(), 51), true);
  Sync::start_adc_10bit();
  Sync::busy_wait_adc_finished();
  check::equal("10 bit in the background", is_near(Sync::get_adc_10bit_result(), 205), true);

  Sync::init();
  conversions = 0;
  check::equal("noise reduction: 10 bit", is_near(Sync::adc_10bit<Wait::Sleep>(), 614), true);
  check::equal("noise reduction: one conversion", conversions, 1);
  check::equal("noise reduction: restores ADIE", bool(ADCSRA & _BV(ADIE)), false);
  check::equal("noise reduction: 8 bit", is_near(Sync::adc_8bit<Wait::Sleep>(), 153), true);
  // Other irqs wake the avr up before the conversion has finished.
  OCR1A = 700;
  TCCR1B = _BV(WGM12) | _BV(CS10);
  TIMSK1 = _BV(OCIE1A);
  check::equal("noise reduction: with other irqs", is_near(Sync::adc_10bit<Wait::Sleep>(), 614), true);
  TIMSK1 = 0;

  Sync::turn_off();
  check::equal("turned off", !(ADCSRA & _BV(ADEN)) && (PRR & _BV(PRADC)), true);
  Sync::init();
  check::equal("turned on again", is_near(Sync::adc_10bit(), 614), true);
  check::equal("global irqs are still enabled", bool(SREG & _BV(SREG_I)), true);
  WithoutIrqs::init();
  check::equal("GlobalIrq::TurnOff", bool(SREG & _BV(SREG_I)), false);
  check::end();
}
ALIBVR_IRQS();
