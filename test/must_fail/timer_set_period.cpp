// EXPECT: Unit A stores the period
#include "timers.h"
using namespace alibvr::timers;
int main() { Timer<1, Config{.mode = Mode::Ctc, .top = 100}>::A::set(5); }
