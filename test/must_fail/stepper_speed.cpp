// EXPECT: max_speed must not be higher than half of the tick_frequency
#include "stepper.h"
using namespace alibvr::stepper;
typedef Motors<{}, StepDirection<{.step = PIN_D4(), .direction = PIN_D5(), .max_speed = 6000}>> M;
ALIBVR_STEPPER(M);
int main() { M::init(); }
ALIBVR_IRQS();
