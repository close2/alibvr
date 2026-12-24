#include "check.h"
#include "adc.h"

using namespace alibvr::adc;

uint8_t volatile conversions;
void count(uint16_t) { conversions = conversions + 1; }

typedef Adc<Ref::V1_1, PIN_ADC3, Mode::FreeRunning, count> FreeRunning;
ALIBVR_ADC(FreeRunning);

typedef Adc<Ref::AVcc, PIN_ADC1> Sync;

ISR(TIMER1_OVF_vect) {}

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

  FreeRunning::init<PIN_ADC3, Ref::V1_1, Mode::TriggerTimer1OvF>();
  check::equal("trigger: ADTS", ADCSRB & 7, 0b110);
  FreeRunning::init();
  check::equal("back to free running: ADTS", ADCSRB & 7, 0);

  Sync::init();
  check::equal("single conversion: no ADATE", bool(ADCSRA & _BV(ADATE)), false);
  check::equal("single conversion: ADMUX", ADMUX, _BV(REFS0) | 1);
  Sync::adc_10bit();
  check::equal("single conversion: finished", Sync::is_adc_finished(), true);

  // Entering the sleep mode starts a conversion on a real avr, but not in
  // simavr.  Another irq has to wake it up, and the result can't be tested.
  TIMSK1 = _BV(TOIE1); TCCR1B = _BV(CS10);
  Sync::adc_10bit<true>();
  check::equal("noise reduction: restores ADIE", bool(ADCSRA & _BV(ADIE)), false);
  check::end();
}
ALIBVR_IRQS();
