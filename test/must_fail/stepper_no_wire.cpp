// EXPECT: Set all pins of the motor: .in1, .in2, .in3 and .in4
#include "stepper.h"
using namespace alibvr::stepper;
typedef Motors<{}, FourWires<{.in1 = PIN_B0(), .in2 = PIN_B1(), .in3 = PIN_B2()}>> M;
ALIBVR_STEPPER(M);
int main() { M::init(); }
ALIBVR_IRQS();
