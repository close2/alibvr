#define F_CPU 8000000

#include "stepper.h"

// [stepper_ex]
using namespace alibvr;

// A driver with step and direction (A4988, DRV8825,...).
typedef stepper::StepDirection<{
  .step = PIN_D4(), .direction = PIN_D5(), .max_speed = 1000, .acceleration = 2000
}> Table;

typedef stepper::Motors<{}, Table> Motors;
ALIBVR_STEPPER(Motors);

int main() {
  Motors::init();
  for (;;) {
    Table::move_to(1600);
    while (Table::is_moving());
    Table::move_to(0);
    while (Table::is_moving());
  }
}
ALIBVR_IRQS();
// [stepper_ex]
