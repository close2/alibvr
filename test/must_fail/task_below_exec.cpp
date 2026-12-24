// EXPECT: line 6 of task_below_exec.cpp must be above ALIBVR_EXEC_TASKS\(\)
#include "tasks.h"
ALIBVR_TASK([](uint8_t) -> uint8_t { return 1; });
int main() { for (;;) ALIBVR_EXEC_TASKS(); }

ALIBVR_TASK([](uint8_t) -> uint8_t { PORTB = 1; return 2; });
ALIBVR_IRQS();
