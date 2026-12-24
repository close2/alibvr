// EXPECT: Timer0 and Timer2 need unit A
#include "timers.h"
using namespace alibvr::timers;
int main() { Timer<2, Config{.mode = Mode::FastPwm, .frequency = 1000, .output_a = Output::NonInverting}>::init(); }
