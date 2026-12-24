#define F_CPU 8000000

#include "stepper.h"

using namespace alibvr;

// [stepper_two]
// The small motor with the ULN2003 board: 4096 half steps are one turn.
typedef stepper::FourWires<{
  .in1 = PIN_B0(), .in2 = PIN_B1(), .in3 = PIN_B2(), .in4 = PIN_B3(),
  .max_speed = 700, .acceleration = 700,
  .release_after_ms = 200  // no current (and no force) while it isn't needed
}> Pointer;

typedef stepper::StepDirection<{
  .step = PIN_D4(), .direction = PIN_D5(), .enable = PIN_D6(),
  .max_speed = 2000, .acceleration = 5000
}> Belt;

typedef stepper::Motors<{.timer = 1}, Pointer, Belt> Motors;
ALIBVR_STEPPER(Motors);
// [stepper_two]

// [stepper_home]
// Moves until the switch (between D7 and GND) is closed.  This is position 0.
void find_home() {
  PIN_D7::setToInput(ports::PullUp::On);
  Belt::move_by(-100000);
  while (PIN_D7::PIN && Belt::is_moving());
  Belt::set_position(0);  // the position of the switch
  Belt::stop();
  while (Belt::is_moving());
  Belt::move_to(0);  // back from where it has stopped
}
// [stepper_home]

int main() {
  Motors::init();
  find_home();
  Pointer::move_to(2048);
  while (Motors::is_moving());
  for (;;) {
    Belt::move_by(200);
    Pointer::move_by(-512);
    while (Motors::is_moving());
  }
}
ALIBVR_IRQS();
