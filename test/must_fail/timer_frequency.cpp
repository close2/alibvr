// EXPECT: This timer can't generate this frequency
#include "timers.h"
using namespace alibvr::timers;
int main() { Timer<2, Config{.mode = Mode::FastPwm, .frequency = 10}>::init(); }
