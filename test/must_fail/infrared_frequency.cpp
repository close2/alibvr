// EXPECT: The frequency of the carrier must be 30000 - 60000
#include "infrared.h"
int main() { alibvr::infrared::Sender<{.frequency = 38}>::init(); }
ALIBVR_IRQS();
