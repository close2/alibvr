#include "check.h"
#include "decimal.h"
#include "ds18b20.h"
#include <string.h>

using namespace alibvr;
using namespace alibvr::ds18b20;

typedef onewire::Bus<PIN_D4> Bus;
typedef onewire::Bus<PIN_D4, {.internal_pull_up = true}> WeakBus;
typedef Sensors<Bus> S;
typedef Sensors<Bus, Resolution::Bits9> Fast;
typedef Sensors<WeakBus, Resolution::Bits9> Weak;

// The example of the datasheet, and one from application note 27
constexpr Address example{0x02, 0x1C, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xA2};
static_assert(example.is_valid() && example.family() == 2);
static_assert(!Address{}.is_valid() && !Address{0x02, 0x1C, 0xB8, 0x01, 0, 0, 0, 0xA3}.is_valid());
// The table of the datasheet
static_assert(Temperature{0x07D0}.degrees() == 125 && Temperature{0x0191}.tenths() == 251);
static_assert(Temperature{int16_t(0xFF5E)}.tenths() == -101 && Temperature{int16_t(0xFF5E)}.degrees() == -10);
static_assert(Temperature{8}.tenths() == 5 && Temperature{-8}.tenths() == -5);
static_assert(Temperature{int16_t(0xFC90)}.degrees() == -55 && Temperature{1} > Temperature{-1});
static_assert(S::measurement_ms == 800 && Fast::measurement_ms == 100);

template <typename D>
consteval bool is_text(D decimal, const char* expected) {
  const char* text = decimal;
  while (*text == *expected && *text) text++, expected++;
  return *text == *expected;
}
static_assert(is_text(text::decimal<1>(int16_t(-5)), "-0.5") && is_text(text::decimal<1>(1254), "125.4"));
static_assert(is_text(text::decimal<2>(uint8_t(255)), "2.55") && is_text(text::decimal<2>(int8_t(0)), "0.00"));
static_assert(is_text(text::decimal<1>(int16_t(-32768)), "-3276.8"));
static_assert(is_text(text::decimal<6>(int16_t(-1)), "-0.000001"));
static_assert(is_text(text::decimal<2>(4294967295ul), "42949672.95"));

int16_t sixteenths(std::optional<Temperature> t) { return t ? t->sixteenths : 9999; }

volatile bool is_noisy = false;
// Other irq handlers must not disturb the bus.
ALIBVR_IRQ_TASK(TIMER2_COMPA, [] { if (is_noisy) __builtin_avr_delay_cycles(F_CPU / 100000); });

int main() {
  check::begin();
  puts("DS18B20 D4 28 11 22 33 44 55 66 = 0191");
  S::init();
  check::equal("present", Bus::reset() == Result::Ok, true);
  check::equal("present, late answer", Bus::reset() == Result::Ok, true);

  // One sensor, without address
  check::equal("start", S::start() == Result::Ok, true);
  check::equal("not finished", S::is_finished(), false);
  check::equal("no result yet", S::read().has_value(), false);
  const uint32_t before = clock::now<uint32_t>();
  while (!S::is_finished());
  check::equal("waiting time", clock::now<uint32_t>() - before > clock::ms_to_units<740>(), true);
  puts("DS18B20 MEASUREMENTS 1");
  check::equal("25.0625", sixteenths(S::read()), 0x0191);
  check::equal("read again", sixteenths(S::read()), 0x0191);
  check::equal("print", strcmp(text::decimal<1>(S::read().value_or(Temperature{}).tenths()).c_str(), "25.1"), 0);
  puts("DS18B20 CORRUPT");
  check::equal("wrong checksum", S::read().has_value(), false);
  check::equal("correct again", S::read().has_value(), true);
  puts("DS18B20 RESTART 0");  // The memory contains 85 degrees
  check::equal("sensor has lost power", S::read().has_value(), false);

  // The undefined bits must be removed, and the sensor must be as fast as expected.
  puts("DS18B20 TEMP 0 FF5E");
  check::equal("start 9 bits", Fast::start() == Result::Ok, true);
  while (!Fast::is_finished());
  check::equal("-10.5", uint16_t(sixteenths(Fast::read())), 0xFF58);
  check::equal("other resolution", S::read().has_value(), false);

  // Many sensors
  puts("DS18B20 D4 28 11 22 33 44 55 67 = 0008");
  puts("DS18B20 D4 28 00 00 00 00 00 00 = FFF8");
  puts("DS18B20 D4 10 01 02 03 04 05 06 = 0000");  // Another family
  Address found[5] = {};
  uint8_t count = 0;
  Bus::Search search;
  while (const auto address = search.next()) found[count++] = *address;
  check::equal("found", count, 4);
  check::equal("search ok", search.result() == Result::Ok, true);
  uint8_t sensors = 0;
  for (const Address& a : found) sensors += S::is_sensor(a);
  check::equal("ds18b20", sensors, 3);
  bool different = true;
  for (uint8_t i = 1; i < 4; i++) for (uint8_t j = 0; j < i; j++) different &= found[i] != found[j];
  check::equal("all are different", different, true);
  check::equal("start all", Fast::start() == Result::Ok, true);
  while (!Fast::is_finished());
  for (const Address& a : found) {
    if (!Fast::is_sensor(a)) {
      check::equal("other family", Fast::read(a).has_value(), false);
      continue;
    }
    // The last byte of the serial number
    const uint16_t expected = a.bytes[6] == 0x67 ? 0x0008 : a.bytes[6] == 0x66 ? 0xFF58 : 0xFFF8;
    check::equal("one of many", uint16_t(sixteenths(Fast::read(a))), expected);
  }
  puts("DS18B20 TEMP 0 0020");
  puts("DS18B20 TEMP 1 0020");
  for (const Address& a : found) if (a.bytes[6] == 0x67) check::equal("start one", Fast::start(a) == Result::Ok, true);
  while (!Fast::is_finished());
  for (const Address& a : found) {
    if (a.bytes[6] == 0x67) check::equal("measured", sixteenths(Fast::read(a)), 0x0020);
    if (a.bytes[6] == 0x66) check::equal("not measured", uint16_t(sixteenths(Fast::read(a))), 0xFF58);
  }

  // With other irqs
  TCCR2A = _BV(WGM21);
  TCCR2B = _BV(CS21);
  OCR2A = F_CPU > 16000000 ? 98 : 48;  // The handler must not need most of the time
  is_noisy = F_CPU >= 8000000;
  TIMSK2 = F_CPU >= 8000000 ? _BV(OCIE2A) : 0;
  bool ok = true;
  for (uint8_t i = 0; i < 10; i++) {
    for (const Address& a : found) if (a.bytes[6] == 0x67) ok = ok && sixteenths(Fast::read(a)) == 0x0020;
  }
  TIMSK2 = 0;
  check::equal("with other irqs", ok, true);

  puts("DS18B20 REMOVE");
  WeakBus::init();
  check::equal("nobody", WeakBus::reset() == Result::NoDevice, true);
  check::equal("nobody: start", Weak::start() == Result::NoDevice, true);
  check::equal("nobody: read", Weak::read().has_value(), false);
  WeakBus::Search nobody;
  check::equal("nobody: search", nobody.next().has_value(), false);
  check::equal("nobody: search result", nobody.result() == Result::NoDevice, true);
  puts("DS18B20 SHORT 1");
  check::equal("short circuit", Weak::start() == Result::BusError, true);
  puts("DS18B20 SHORT 0");
  puts("DS18B20 D4 28 77 22 33 44 55 66 = 0123");
  WeakBus::init();
  WeakBus::Search again;
  const auto address = again.next();
  check::equal("found again", address && address->bytes[1] == 0x77, true);
  check::equal("only one", again.next().has_value(), false);
  check::equal("only one: result", again.result() == Result::Ok, true);
  check::equal("internal pull up", Weak::start() == Result::Ok, true);
  check::end();
}
ALIBVR_IRQS();
