// EXPECT: Registers need an \(u\)int16_t
#include "modbus.h"
using namespace alibvr::modbus;
uint8_t value;
typedef Slave<Config{}, Register<10, &value>> S;
ALIBVR_MODBUS(S);
int main() {
  S::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
