#define F_CPU 8000000

#include "twi.h"
#include "uart.h"

using namespace alibvr;

// [twi_write]
typedef twi::Master<twi::Config{.frequency = 400000}> Bus;
typedef twi::Device<Bus, 0x68> Rtc;  // A clock (DS1307)

twi::Result start_clock() {
  // Register 0 contains the seconds.  The highest bit stops the clock.
  return Rtc::write_register(0, 0);
}

bool read_time(uint8_t (&seconds_minutes_hours)[3]) {
  return Rtc::read_registers(0, seconds_minutes_hours) == twi::Result::Ok;
}
// [twi_write]

// [twi_raw]
// An eeprom with 16 bit addresses.
std::optional<uint8_t> read_eeprom(uint16_t address) {
  const uint8_t tx[] = {uint8_t(address >> 8), uint8_t(address)};
  uint8_t rx[1];
  if (Bus::write_read(0x50, tx, rx) != twi::Result::Ok) return {};
  return rx[0];
}
// [twi_raw]

typedef uart::Uart<uart::Config{}> Serial;

// [twi_scan]
void print_all_devices() {
  for (uint8_t address = 0x08; address < 0x78; address++) {
    if (Bus::is_present(address)) Serial::print(text::Hex(address), "\r\n");
  }
}
// [twi_scan]

// [twi_slave]
// Behaves like a sensor with 8 registers.
volatile uint8_t registers[8];
uint8_t number;  // The register which is used next
bool is_number;  // The first byte is the number of the register.

typedef twi::Slave<twi::SlaveConfig{
  .address = 0x42,
  .on_start = [](bool is_read) { is_number = !is_read; },
  .on_receive = [](uint8_t c) {
    if (is_number) number = c;
    else registers[number++ % 8] = c;
    is_number = false;
  },
  .on_request = []() -> uint8_t { return registers[number++ % 8]; }
}> Slave;
ALIBVR_TWI_SLAVE(Slave);
// [twi_slave]

int main() {
  Bus::init();
  Serial::init();
  print_all_devices();
  uint8_t time[3];
  if (start_clock() == twi::Result::Ok && read_time(time)) registers[0] = time[0];
  registers[1] = read_eeprom(1000).value_or(0);

  Slave::init();
  for (;;);
}
ALIBVR_IRQS();
