#include "check.h"
#include "clock.h"
#include "dht.h"

using namespace alibvr;
using namespace alibvr::dht;

// The examples of the datasheet: 65.2 %, 35.1 and -10.1 degrees
constexpr uint8_t warm[] = {0x02, 0x8C, 0x01, 0x5F, 0xEE};
constexpr uint8_t cold[] = {0x02, 0x8C, 0x80, 0x65, 0x73};
constexpr uint8_t wrong[] = {0x02, 0x8C, 0x80, 0x65, 0x72};
constexpr uint8_t dht11[] = {45, 0, 23, 5, 73};
constexpr uint8_t dht11_cold[] = {45, 0, 1, 0x82, 176};
static_assert(_decode(Type::Dht22, warm)->temperature == 351 && _decode(Type::Dht22, warm)->humidity == 652);
static_assert(_decode(Type::Dht22, cold)->temperature == -101 && !_decode(Type::Dht22, wrong));
static_assert(_decode(Type::Dht11, dht11)->temperature == 235 && _decode(Type::Dht11, dht11)->humidity == 450);
static_assert(_decode(Type::Dht11, dht11_cold)->temperature == -12);

typedef Sensor<PIN_D4> S;
typedef Sensor<PIN_D4, {.internal_pull_up = false}> External;
typedef Sensor<PIN_D4, {.type = Type::Dht11}> Blue;

volatile uint16_t irqs_executed;
// Needs 10 us
ALIBVR_IRQ_TASK(TIMER2_COMPA, [] {
  irqs_executed = irqs_executed + 1;
  __builtin_avr_delay_cycles(F_CPU / 1000000 * 10);
});

void pause() { __builtin_avr_delay_cycles(F_CPU / 100); }

template <typename Sensor>
void check_values(const char* name, int16_t temperature, uint16_t humidity) {
  pause();
  const auto result = Sensor::read();
  check::equal(name, result.has_value(), true);
  if (!result) return;
  check::equal("  temperature", uint16_t(result->temperature), uint16_t(temperature));
  check::equal("  humidity", result->humidity, humidity);
}

int main() {
  check::begin();
  puts("DHT22 D4 028C 015F EE");
  S::init();
  check_values<S>("warm", 351, 652);
  puts("DHT22 D4 028C 8065 73");
  check_values<S>("cold", -101, 652);
  check_values<S>("slow answer", -101, 652);
  puts("DHT READS 3");
  puts("DHT22 D4 028C 8065 72");
  check::equal("wrong checksum", S::read().has_value(), false);
  puts("DHT22 D4 03E8 0000 EB");
  check_values<S>("many 0", 0, 1000);
  puts("DHT22 D4 03FF 81FF 82");
  check_values<S>("many 1", -511, 1023);

  // The clock must not miss any overflow
  const uint16_t start = clock::now<uint16_t>();
  const uint16_t timer_start = TCNT1;
  TCCR1B = _BV(CS11) | _BV(CS10);  // The same prescale
  check::equal("again", S::read().has_value(), true);
  const uint16_t difference = uint16_t(clock::now<uint16_t>() - start) - uint16_t(TCNT1 - timer_start);
  check::equal("the clock is correct", difference < 4, true);

  pause();
  puts("DHT LENGTH 20");
  check::equal("too short", S::read().has_value(), false);
  pause();
  puts("DHT MUTE 1");
  check::equal("no sensor", S::read().has_value(), false);
  check::equal("irqs are still enabled", SREG >> SREG_I, 1);
  puts("DHT MUTE 0");

  External::init();
  puts("DHT22 D4 0190 00C8 59");
  check_values<External>("external pull up", 200, 400);

#if F_CPU >= 8000000
  // Other irqs are executed while the sensor is sending
  TCCR2A = _BV(WGM21);
  TCCR2B = _BV(CS22);  // F_CPU / 64
  OCR2A = F_CPU / 1000000 * 3 / 2;  // about every 100 us
  TIMSK2 = _BV(OCIE2A);
  bool ok = true;
  for (uint8_t i = 0; i < 20; i++) {
    pause();
    const auto result = External::read();
    ok = ok && result && result->temperature == 200;
  }
  TIMSK2 = 0;
  check::equal("with other irqs", ok, true);
  check::equal("irqs were executed", irqs_executed > 500, true);
#endif

  Blue::init();
  puts("DHT11 D4 2D00 1705 49");
  check_values<Blue>("DHT11", 235, 450);
  cli();
  pause();
  check::equal("without irqs", Blue::read().has_value(), true);
  check::equal("irqs are still disabled", SREG >> SREG_I, 0);
  check::end();
}
ALIBVR_IRQS();
