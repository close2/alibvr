// EXPECT: The height must be 64 or 32
#include "ssd1306.h"
int main() { (void) alibvr::ssd1306::Display<alibvr::twi::Master<>, {.height = 128}>::init(); }
