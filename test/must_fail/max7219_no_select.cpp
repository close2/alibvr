// EXPECT: Set the pin which is connected to CS
#include "max7219.h"
int main() { alibvr::max7219::Matrix<{.count = 2}>::init(); }
