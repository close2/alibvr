// EXPECT: too long
#include "clock.h"
int main() { return alibvr::clock::ms_to_units<100000000>() == 0; }
