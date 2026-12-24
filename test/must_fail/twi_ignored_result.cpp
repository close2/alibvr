// EXPECT: ignoring returned value of type 'alibvr::twi::Result'
#include "twi.h"
int main() { alibvr::twi::Device<alibvr::twi::Master<>, 0x50>::write_register(1, 2); }
