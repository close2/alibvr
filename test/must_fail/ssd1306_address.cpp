// EXPECT: The address must be 0x3C or 0x3D
#include "ssd1306.h"
int main() { (void) alibvr::ssd1306::Display<alibvr::twi::Master<>, {.address = 0x78}>::init(); }
