// EXPECT: Set the pin which is connected to the latch
#include "shift_register.h"
int main() { alibvr::shift_register::Outputs<{.count = 2}>::init(); }
