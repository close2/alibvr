#define F_CPU 8000000

#include "ws2812.h"

#include <util/delay.h>

// [ws2812_ex]
using namespace alibvr;

typedef ws2812::Strip<PIN_D6> Strip;

int main() {
  Strip::init();
  ws2812::Color colors[8] = {{.red = 255}, {.green = 255}, {.blue = 255}};
  for (;;) {
    Strip::write(colors);
    // Every led gets the color of the previous one.
    const ws2812::Color last = colors[7];
    for (uint8_t i = 7; i > 0; i--) colors[i] = colors[i - 1];
    colors[0] = last;
    _delay_ms(100);
  }
}
// [ws2812_ex]
