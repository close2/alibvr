#define F_CPU 16000000

#include "clock.h"
#include "ws2812.h"

using namespace alibvr;

// [ws2812_rainbow]
typedef ws2812::Strip<PIN_D6> Strip;

// A moving rainbow on 300 leds.  An array would need 900 of the 2048 bytes RAM.
void rainbow(uint8_t start) {
  Strip::write(300, [=](uint16_t number) {
    return ws2812::hsv(start + number, 255, 40);
  });
}
// [ws2812_rainbow]

// [ws2812_white]
typedef ws2812::Strip<PIN_B0, {.order = ws2812::Order::Grbw}> Lamp;

void set_lamp(uint8_t brightness) {
  constexpr ws2812::ColorWhite warm = {.red = 60, .white = 255};
  Lamp::fill(12, ws2812::dim(warm, brightness));
}
// [ws2812_white]

int main() {
  Strip::init();
  Lamp::init();
  set_lamp(100);
  for (;;) rainbow(clock::now<uint32_t>() >> 12);
}
ALIBVR_IRQS();
