// EXPECT: Set the pins of the motor: .step and .direction
#include "stepper.h"
using namespace alibvr::stepper;
typedef Motors<{}, StepDirection<{.step = PIN_D4()}>> M;
ALIBVR_STEPPER(M);
int main() { M::init(); }
ALIBVR_IRQS();
