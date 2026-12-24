#define F_CPU 8000000

#include "spi.h"

using namespace alibvr;

// [spi_bytes]
typedef spi::Device<PIN_C0, spi::Config{.max_frequency = 4000000}> Flash;

void read_flash(uint32_t address, std::span<uint8_t> destination) {
  const auto flash = Flash::select();
  const uint8_t command[] = {0x03, uint8_t(address >> 16), uint8_t(address >> 8), uint8_t(address)};
  flash.write(command);
  flash.read(destination);
}
// [spi_bytes]

// [spi_slave]
// The master sends the number of a register, and gets its value with the next
// byte.
volatile uint8_t registers[8];

typedef spi::Slave<spi::SlaveConfig{
  .on_byte = [](uint8_t number) -> uint8_t { return registers[number % 8]; }
}> Slave;
ALIBVR_SPI_SLAVE(Slave);
// [spi_slave]

// [spi_slave_buffer]
typedef spi::Slave<spi::SlaveConfig{.tx_buffer = 8, .rx_buffer = 8}> Buffered;

void handle_commands() {
  if (const auto command = Buffered::read()) {
    if (*command == 'v') Buffered::write(42);
  }
}
// [spi_slave_buffer]

int main() {
  Flash::init();
  uint8_t bytes[10];
  read_flash(0, bytes);

  registers[0] = bytes[0];
  Slave::init();
  for (;;);
}
ALIBVR_IRQS();
