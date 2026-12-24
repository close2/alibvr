// EXPECT: All pulses together don't fit
#include "servo.h"
using namespace alibvr::servo;
int main() {
  Servos<Config{}, PIN_B0, PIN_B1, PIN_B2, PIN_B3, PIN_B4, PIN_B5, PIN_D2, PIN_D3, PIN_D4>::init();
}
