#define F_CPU 8000000

#include "analog_comparator.h"

// [analog_comparator_ex]
using namespace alibvr;

typedef PIN_C1 Motor;

void turn_motor_off() { Motor::PORT = 0; }

// Compares the current of a motor (a voltage at PIN_AIN0) with a potentiometer (PIN_AIN1).
typedef analog_comparator::Comparator<{
  .edge = analog_comparator::Edge::Rising,
  .task = turn_motor_off
}> Overcurrent;
ALIBVR_ANALOG_COMPARATOR(Overcurrent);

int main() {
  Overcurrent::init();
  Motor::PORT = !Overcurrent::is_higher();
  Motor::DDR = ports::DataDirection::Output;
  for (;;);
}
ALIBVR_IRQS();
// [analog_comparator_ex]
