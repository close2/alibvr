#include "check.h"
#include "ws2812.h"
#include "clock.h"

using namespace alibvr;
using namespace alibvr::ws2812;

// Compile time results.  0.32 and 0.7 us
consteval bool is(uint32_t f_cpu, uint8_t high_0, uint8_t high_1, uint8_t low) {
  const _Timing t = _timing(f_cpu);
  return t.high_0 == high_0 && t.high_1 == high_1 && t.low == low;
}
static_assert(is(8000000, 3, 6, 5) && is(16000000, 5, 11, 10) && is(20000000, 6, 14, 12));
static_assert(is(12000000, 4, 8, 7) && is(1000000, 0, 0, 0) && is(4000000, 0, 0, 0));

consteval bool same(Color a, Color b) {
  return a.red == b.red && a.green == b.green && a.blue == b.blue;
}
static_assert(same(hsv(0), {255, 0, 0}) && same(hsv(85), {1, 255, 0}) && same(hsv(170), {0, 3, 255}));
static_assert(same(hsv(43), {253, 255, 0}) && same(hsv(200, 0, 90), {90, 90, 90}));
static_assert(same(hsv(0, 255, 100), {100, 0, 0}) && same(hsv(77, 255, 0), {0, 0, 0}));
// The rainbow has no jumps, one color is always at the maximum and one always off.
static_assert([] {
  const auto is_near = [](int a, int b) { return a - b <= 6 && b - a <= 6; };
  for (int hue = 0; hue < 256; hue++) {
    const Color a = hsv(hue), b = hsv(uint8_t(hue + 1));
    if (!is_near(a.red, b.red) || !is_near(a.green, b.green) || !is_near(a.blue, b.blue)) return false;
    if (a.red != 255 && a.green != 255 && a.blue != 255) return false;
    if (a.red != 0 && a.green != 0 && a.blue != 0) return false;
  }
  return true;
}());
static_assert(same(dim(Color{255, 100, 1}, 255), {255, 100, 1}));
static_assert(same(dim(Color{255, 100, 1}, 127), {127, 50, 0}));
static_assert(dim(ColorWhite{0, 0, 0, 200}, 0).white == 0);

#if F_CPU < 8000000
// Impossible.  See test/must_fail/ws2812_frequency.cpp
int main() {
  check::begin();
  check::end();
}
#else

typedef Strip<PIN_D6> Grb;
typedef Strip<PIN_D6, {.order = Order::Rgb, .irqs = Irqs::Disabled}> Rgb;
typedef Strip<PIN_D6, {.order = Order::Grbw}> Grbw;
typedef Strip<PIN_D6, {.order = Order::Rgbw, .reset_us = 280}> Rgbw;

// Changes another pin of the same port.
volatile uint16_t irq_count;
ISR(TIMER2_COMPA_vect) {
  PIND = _BV(5);
  irq_count = irq_count + 1;
}

int main() {
  check::begin();
  puts("WS2812 D6 8.9 280");
  Grb::init();
  Color colors[] = {{0x12, 0x34, 0x56}, {.blue = 0xFF}, {0x81, 0, 0x7E}};
  Grb::write(colors);
  puts("WS2812 = 34 12 56 00 00 FF 00 81 7E");
  Rgb::write(colors);
  puts("WS2812 = 12 34 56 00 00 FF 81 00 7E");
  Grb::write(3, [](uint16_t i) { return Color{.red = uint8_t(i + 1)}; });
  puts("WS2812 = 00 01 00 00 02 00 00 03 00");
  Grb::fill(2, {1, 2, 3});
  puts("WS2812 = 02 01 03 02 01 03");
  Grbw::fill(2, {1, 2, 3, 0xAA});
  puts("WS2812 = 02 01 03 AA 02 01 03 AA");
  Rgbw::fill(1, {1, 2, 3, 0x55});
  puts("WS2812 = 01 02 03 55");
  Grb::write(0, [](uint16_t) { return Color(); });
  puts("WS2812 COUNT 0");
  check::equal("the pin is low", PORTD & _BV(6), 0);

  // Now there are irqs between the leds.  Without optimization they are too long for old ones.
#ifdef __OPTIMIZE_SIZE__
  puts("WS2812 PAUSE 8.9");
#else
  puts("WS2812 PAUSE 50");
#endif

  // The clock must not lose anything.  Timer1 is the reference with the same speed.
  TCCR1B = _BV(CS11) | _BV(CS10);
  uint16_t start_1 = TCNT1;
  uint16_t start = clock::now<uint16_t>();
  Grb::fill(300, {});
  uint16_t difference = (TCNT1 - start_1) - (clock::now<uint16_t>() - start);
  check::equal("the clock is correct", uint16_t(difference + 2) <= 4, true);
  puts("WS2812 COUNT 900");
  check::equal("irqs are still enabled", SREG & _BV(SREG_I), _BV(SREG_I));

  // As many leds as the README allows
  constexpr uint16_t leds = F_CPU == 8000000 ? 50 : 28;
  start_1 = TCNT1;
  start = clock::now<uint16_t>();
  Rgb::fill(leds, {});
  difference = (TCNT1 - start_1) - (clock::now<uint16_t>() - start);
  check::equal("the clock without irqs", uint16_t(difference + 2) <= 4, true);
  puts(F_CPU == 8000000 ? "WS2812 COUNT 150" : "WS2812 COUNT 84");
  check::equal("irqs are enabled again", SREG & _BV(SREG_I), _BV(SREG_I));

  // An irq handler which changes the same port
  puts("WS2812 PAUSE 50");
  DDRD |= _BV(5);
  PORTD &= ~_BV(5);
  OCR2A = 96;
  TCCR2A = _BV(WGM21);
  TIMSK2 = _BV(OCIE2A);
  TCCR2B = _BV(CS21);
  Grb::fill(200, {0x55, 0x55, 0x55});
  TIMSK2 = 0;
  check::equal("the irq handler was executed", irq_count > 40, true);
  check::equal("and could change its pin", bool(PORTD & _BV(5)), irq_count & 1);
  puts("WS2812 COUNT 600");

  cli();
  Grb::fill(2, {});
  check::equal("irqs are still disabled", SREG & _BV(SREG_I), 0);
  sei();
  puts("WS2812 = 00 00 00 00 00 00");
  check::end();
}
#endif
ALIBVR_IRQS();
