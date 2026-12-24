// EXPECT: template constraint failure|constraints not satisfied
#include "servo.h"
#include "shift_register.h"
typedef alibvr::shift_register::Outputs<{.latch = PIN_B1()}> Outputs;
int main() { alibvr::servo::Servos<{}, Outputs::Pin<0>>::init(); }
