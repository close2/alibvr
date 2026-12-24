// EXPECT: Only register comparators with a task
#include "analog_comparator.h"
typedef alibvr::analog_comparator::Comparator<> Comparator;
ALIBVR_ANALOG_COMPARATOR(Comparator);
int main() { Comparator::init(); }
ALIBVR_IRQS();
