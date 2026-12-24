// EXPECT: The motor needs more than 32767 steps to stop
#include "stepper.h"
using namespace alibvr::stepper;
typedef Motors<{}, StepDirection<{.step = PIN_D4(), .direction = PIN_D5(), .max_speed = 5000, .acceleration = 100}>> M;
ALIBVR_STEPPER(M);
int main() { M::init(); }
ALIBVR_IRQS();
