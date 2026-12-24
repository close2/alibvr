// EXPECT: The same pin is used more than once
#include "encoder.h"
int main() { alibvr::encoder::Encoder<{.a = PIN_C0(), .b = PIN_C0()}>::init(); }
