// Compiled as second .cpp file of irqs.cpp.  The order of the headers must not matter.
#include "power.h"
#include "tasks.h"
#include "adc.h"
#include "ports.h"
#include "buffer.h"
uint16_t clock_of_second_file() { return alibvr::clock::Clock; }
