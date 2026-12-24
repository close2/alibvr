#include "ports.h"

int main(void) {
// [led_ex]
  typedef PIN_C2 Led;

  Led::DDR = alibvr::ports::DataDirection::Output;   // Put Led pin into output mode.
  Led::PORT = 1;  // Set Led pin output to high. (I.e. turn it on.)
// [led_ex]
  
  for (;;);
  return 0;
}
