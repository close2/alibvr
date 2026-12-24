#define F_CPU 8000000

#include "timers.h"

using namespace alibvr::timers;

// «TIMER_TASK»
// Executed exactly 1000 times per second.
void every_ms() { PIN_C1::toggle(); }

typedef Timer<2, Config{.mode = Mode::Ctc, .frequency = 1000, .task_a = every_ms}> Ticker;
ALIBVR_TIMER(Ticker);
/*¤*/

// «TIMER_SERVO»
// Servos expect a pulse of 1 - 2 ms, 50 times per second.
typedef Timer<1, Config{
  .mode = Mode::FastPwm,
  .frequency = 50,
  .output_a = Output::NonInverting,  // PIN_OC1A
  .output_b = Output::NonInverting   // PIN_OC1B
}> Servos;

void center_servos() {
  Servos::A::set(Servos::us_to_ticks<1500>());
  Servos::B::set(Servos::us_to_ticks<1500>());
}
/*¤*/

// «TIMER_CLOCK_PWM»
// Timer0 is shared with the system clock.  Only possible without any frequency.
typedef Timer<0, Config{.mode = Mode::FastPwm, .output_a = Output::NonInverting}> Fan;
/*¤*/

int main() {
  PIN_C1::DDR = 1;
  center_servos();
  // «TIMER_INIT»
  Ticker::init();
  Servos::init();
  /*¤*/
  Fan::A::set(100);
  Fan::init();
  for (;;);
}
// «TIMER_IRQS»
ALIBVR_IRQS();
/*¤*/
