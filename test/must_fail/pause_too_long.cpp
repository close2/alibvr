// EXPECT: -Werror=overflow
#include "tasks.h"
uint8_t f(uint8_t) { return alibvr::clock::ms_to_units<100>(); }
ALIBVR_TASK(f);
int main() { ALIBVR_EXEC_TASKS(); }
ALIBVR_IRQS();
