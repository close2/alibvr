#include "irqs.h"
void f() {}
ALIBVR_IRQ_TASK(INT0, f);
