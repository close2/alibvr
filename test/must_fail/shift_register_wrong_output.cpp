// EXPECT: There is no output with this number
#include "shift_register.h"
int main() { alibvr::shift_register::Outputs<{.latch = PIN_B1()}>::Pin<8>::PORT = 1; }
