// EXPECT: no match for 'operator='
#include "ports.h"
int main() { PIN_B1::DDR = alibvr::ports::PullUp::On; }
