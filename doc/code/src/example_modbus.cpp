#define F_CPU 8000000

#include "modbus.h"

// [modbus_ex]
using namespace alibvr;
using namespace alibvr::modbus;

uint16_t values[10];  // The master may read and write them.

typedef Slave<
  Config{.address = 7, .baud = 9600},
  Register<100, &values>,                                        // 100 - 109
  InputRegister<0, [] { return clock::now<uint16_t>(); }>,       // read only
  Coil<0, [] { return bool(PIN_C1::PORT); }, [](bool on) { PIN_C1::PORT = on; }>
> Modbus;
ALIBVR_MODBUS(Modbus);

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Modbus::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
// [modbus_ex]
