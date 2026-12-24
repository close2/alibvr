// FLAGS: -UF_CPU
// FLAGS: -DF_CPU=1000000UL
// EXPECT: WS2812 leds need short and exact pulses
#include "ws2812.h"
int main() { alibvr::ws2812::Strip<PIN_D6>::init(); }
