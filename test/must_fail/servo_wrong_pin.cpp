// EXPECT: There is no servo at this pin
#include "servo.h"
int main() { alibvr::servo::Servos<{}, PIN_B0>::set<PIN_B1>(1500); }
