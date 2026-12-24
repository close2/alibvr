# SPI

<!-- snippet: doc/code/src/example_spi.cpp spi_ex -->
```C++
using namespace alibvr;
using namespace alibvr::spi;

// An analog to digital converter with 12 bits (MCP3208)
typedef Device<PIN_C0, Config{.max_frequency = 1000000, .mode = 0}> Adc;

uint16_t read_adc(uint8_t channel) {
  const auto adc = Adc::select();
  adc.transfer(0b110 | channel >> 2);
  const uint8_t high = adc.transfer(channel << 6);
  const uint8_t low = adc.transfer();
  return (high & 0xF) << 8 | low;
}  // Not selected any more.

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Adc::init();
  for (;;) PIN_C1::PORT = read_adc(0) > 2047;
}
```
<!-- end snippet -->

| Pin | Name | Connected with |
| --- | ---- | -------------- |
| 13 (B5) | `PIN_SCK` | the clock of all devices |
| 11 (B3) | `PIN_MOSI` | SDI, DI, SI,... of all devices |
| 12 (B4) | `PIN_MISO` | SDO, DO, SO,... of all devices |
| any | your choice | CS, SS, CE,... of one device |


## Settings

Every device has its own settings.  They are applied when it is selected:

<!-- snippet: src/spi.h spi_config -->
```C++
struct Config {
  /// @brief In Hz.  The fastest possible frequency, which isn't higher, is
  /// used: F_CPU / 2, / 4,... / 128.
  uint32_t max_frequency = 1000000;

  /// @brief 0 - 3.  See the datasheet of the device.
  /// - 0: The clock is low if idle, and data is read when it rises.
  /// - 1: The clock is low if idle, and data is read when it falls.
  /// - 2: The clock is high if idle, and data is read when it falls.
  /// - 3: The clock is high if idle, and data is read when it rises.
  uint8_t mode = 0;

  bool lsb_first = false;
};
```
<!-- end snippet -->


## Transferring bytes

`select()` returns an object.  The device is selected until this object is
destroyed, which happens automatically at the end of the block or function.  It
is not possible to transfer anything without selecting a device first, or to
forget to deselect it.  ([How this works](cpp/types.md#objects-which-clean-up))

* `transfer(byte)` sends a byte and returns the byte which is received at the same
  time.
* `transfer()` sends 0xFF.
* `write(bytes)` sends an array (or everything else which can be converted to
  `std::span`).
* `read(bytes)` receives as many bytes as fit into the array.

<!-- snippet: doc/code/src/spi_examples.cpp spi_bytes -->
```C++
typedef spi::Device<PIN_C0, spi::Config{.max_frequency = 4000000}> Flash;

void read_flash(uint32_t address, std::span<uint8_t> destination) {
  const auto flash = Flash::select();
  const uint8_t command[] = {0x03, uint8_t(address >> 16), uint8_t(address >> 8), uint8_t(address)};
  flash.write(command);
  flash.read(destination);
}
```
<!-- end snippet -->

All those functions wait.  There is no version with irqs: at F_CPU / 2 a byte is
transferred in 16 cycles, but an irq handler needs more than 30.


## Rules

* Call `init()` of _all_ devices before you select the first one.
* Never select two devices at the same time.
* Pin 10 (`PIN_SS`, B2) always becomes an output, even if you don't use it.  As
  input it could switch the avr to slave mode.  You may use it as output for
  anything you want.


## The avr as slave

Another avr (or a Raspberry Pi) is the master.  Pin 10 is the input which
selects us.

<!-- snippet: doc/code/src/spi_examples.cpp spi_slave -->
```C++
// The master sends the number of a register, and gets its value with the next
// byte.
volatile uint8_t registers[8];

typedef spi::Slave<spi::SlaveConfig{
  .on_byte = [](uint8_t number) -> uint8_t { return registers[number % 8]; }
}> Slave;
ALIBVR_SPI_SLAVE(Slave);
```
<!-- end snippet -->

The function is executed in the irq handler.  As sending and receiving happens at
the same time, the result is sent together with the _next_ byte.

If you can't answer immediately use buffers instead:

<!-- snippet: doc/code/src/spi_examples.cpp spi_slave_buffer -->
```C++
typedef spi::Slave<spi::SlaveConfig{.tx_buffer = 8, .rx_buffer = 8}> Buffered;

void handle_commands() {
  if (const auto command = Buffered::read()) {
    if (*command == 'v') Buffered::write(42);
  }
}
```
<!-- end snippet -->

All settings:

<!-- snippet: src/spi.h spi_slave_config -->
```C++
struct SlaveConfig {
  uint8_t mode = 0;
  bool lsb_first = false;

  /// @brief Executed in the irq handler for every received byte.  The
  /// result is sent when the master transfers the _next_ byte.
  uint8_t (*on_byte)(uint8_t) = nullptr;

  /// @brief The number of bytes which can wait for write() and read().
  uint8_t tx_buffer = 0;
  uint8_t rx_buffer = 0;
  /// @brief Sent if there is nothing else to send.
  uint8_t idle = 0xFF;
};
```
<!-- end snippet -->

The master must not be faster than F_CPU / 4, and it has to wait between two
bytes until the irq handler has finished: 100 cycles are usually enough, but the
irq handlers of the clock or the uart may delay it.

`is_selected()` returns the state of pin 10.  If you need to know when a new
message starts, use a [pin irq](README_PIN_IRQS.md) for it.


## What was tested?

Master and slave are tested in the simulator, which ignores mode and frequency.
Nothing has been tested on a real avr yet.
