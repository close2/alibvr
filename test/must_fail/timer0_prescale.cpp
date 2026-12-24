// EXPECT: Timer0 is used by the system clock
#include "timers.h"
using namespace alibvr::timers;
int main() { Timer<0, Config{.mode = Mode::FastPwm, .prescale = ClockSelect::Clock8}>::init(); }
