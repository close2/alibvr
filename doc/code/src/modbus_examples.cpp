#define F_CPU 8000000

#include "modbus.h"
#include "timers.h"

using namespace alibvr;

typedef timers::Timer<2, timers::Config{
  .mode = timers::Mode::FastPwm,
  .output_b = timers::Output::NonInverting
}> Pwm;

// [modbus_function]
uint16_t get_brightness() { return Pwm::B::get(); }
bool set_brightness(uint16_t value) {
  if (value > 255) return false;  // The master gets an error (illegal data value).
  Pwm::B::set(value);
  return true;
}
// [modbus_function]

bool alarms[12];
int16_t temperature;

// [modbus_rs485]
typedef modbus::Slave<
  modbus::Config{
    .address = 7,
    .protocol = modbus::Protocol::Ascii,
    .baud = 9600,
    .tx_active_task = [](bool on) { PIN_D2::PORT = on; },  // DE and /RE
    .buffer = 64
  },
  modbus::Register<0, get_brightness, set_brightness>,
  modbus::InputRegister<0, &temperature>,
  modbus::DiscreteInput<0, &alarms>  // 0 - 11
> Modbus;
ALIBVR_MODBUS(Modbus);
// [modbus_rs485]

ALIBVR_SLEEP_IF_IDLE();

int main() {
  PIN_D2::DDR = ports::DataDirection::Output;
  Pwm::init();
  Modbus::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
