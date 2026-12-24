// EXPECT: The display doesn't have that many digits
#include "max7219.h"
int main() { alibvr::max7219::Digits<{.select = PIN_B2()}>::print_number<{.first = 1, .width = 8}>(5); }
