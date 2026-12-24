#define F_CPU 8000000

#include "tasks.h"
#include "timers.h"

// [timer_ex_pwm]
using namespace alibvr::timers;

typedef Timer<2, Config{
  .mode = Mode::FastPwm,
  .prescale = ClockSelect::Clock64,
  .output_a = Output::NonInverting  // PIN_OC2A
}> Dimmer;

// Makes the led brighter and darker again.
uint16_t fade(uint16_t) {
  static uint8_t brightness = 0;
  static int8_t step = 1;
  brightness += step;
  if (brightness == 0 || brightness == Dimmer::top) step = -step;
  Dimmer::A::set(brightness);
  return alibvr::clock::ms_to_units<4>();
}
ALIBVR_TASK(fade);

int main() {
  Dimmer::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [timer_ex_pwm]
