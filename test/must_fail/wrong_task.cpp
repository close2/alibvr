// EXPECT: A task must be a function
#include "tasks.h"
uint16_t f(uint8_t) { return 1; }
ALIBVR_TASK(f);
int main() { ALIBVR_EXEC_TASKS(); }
ALIBVR_IRQS();
