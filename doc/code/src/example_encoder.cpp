#define F_CPU 8000000

#include "encoder.h"
#include "timers.h"

// [encoder_ex]
using namespace alibvr;

// The middle contact is connected with GND.
typedef encoder::Encoder<{.a = PIN_D4(), .b = PIN_D5(), .min = 0, .max = 25}> Knob;
ALIBVR_ENCODER(Knob);

typedef timers::Timer<2, {
  .mode = timers::Mode::FastPwm,
  .output_a = timers::Output::NonInverting  // PIN_OC2A
}> Lamp;

int main() {
  Knob::init();
  Lamp::init();
  for (;;) Lamp::A::set(Knob::position() * 10);
}
ALIBVR_IRQS();
// [encoder_ex]
