// EXPECT: steps_per_click must be 1, 2 or 4
#include "encoder.h"
int main() { alibvr::encoder::Encoder<{.a = PIN_C0(), .b = PIN_C1(), .steps_per_click = 3}>::init(); }
