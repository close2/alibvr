// Also tested by test/sim/i2c_recipes.cpp
#include "text.h"
#include "twi.h"

#include <algorithm>
#include <util/delay.h>

// [recipe_bus]
using namespace alibvr;

// The PCF8574 doesn't allow more than 100 kHz.  With 1 MHz the avr isn't fast enough.
typedef twi::Master<{.frequency = std::min<uint32_t>(100000, F_CPU / 16)}> Bus;
// [recipe_bus]

// [recipe_pcf8574]
// 8 additional pins.  0x20 - 0x27, PCF8574A: 0x38 - 0x3F
constexpr uint8_t expander = 0x20;

// 0: low, 1: input with a weak pull up, or a high output with nearly no current.
twi::Result expander_write(uint8_t pins) {
  return Bus::write(expander, std::array{pins});
}

std::optional<uint8_t> expander_read() {
  uint8_t pins[1];
  if (Bus::read(expander, pins) != twi::Result::Ok) return {};
  return pins[0];
}
// [recipe_pcf8574]

// [recipe_mcp23017]
// 16 additional pins.  0x20 - 0x27.  The lower byte is port A, the higher one port B.
typedef twi::Device<Bus, 0x20, std::endian::little> Mcp23017;

twi::Result mcp23017_init(uint16_t inputs) {
  const auto result = Mcp23017::write_register<uint16_t>(0x0C, inputs);  // pull ups
  if (result != twi::Result::Ok) return result;
  return Mcp23017::write_register<uint16_t>(0x00, inputs);  // 1: input, 0: output
}
twi::Result mcp23017_write(uint16_t pins) { return Mcp23017::write_register<uint16_t>(0x14, pins); }
std::optional<uint16_t> mcp23017_read() { return Mcp23017::read_register<uint16_t>(0x12); }
// [recipe_mcp23017]

// [recipe_lm75]
typedef twi::Device<Bus, 0x48> Lm75;  // 0x48 - 0x4F

// In 1/10 °C.
std::optional<int16_t> lm75_temperature() {
  const auto value = Lm75::read_register<int16_t>(0);
  if (!value) return {};
  return (*value >> 7) * 5;  // The upper 9 bits are the temperature in 1/2 °C.
}
// [recipe_lm75]

// [recipe_24c02]
// An eeprom with 256 bytes.  0x50 - 0x57
typedef twi::Device<Bus, 0x50> Eeprom;
constexpr uint8_t page_size = 8;

twi::Result eeprom_write(uint8_t address, std::span<const uint8_t> bytes) {
  while (!bytes.empty()) {
    // A single transmission can only write to one page.
    const uint8_t free = page_size - address % page_size;
    const uint8_t count = bytes.size() < free ? bytes.size() : free;
    uint8_t message[1 + page_size] = {address};
    for (uint8_t i = 0; i < count; i++) message[1 + i] = bytes[i];
    const auto result = Bus::write(0x50, {message, size_t(1 + count)});
    if (result != twi::Result::Ok) return result;
    // The eeprom doesn't answer while it is writing (up to 10 ms).
    for (uint8_t i = 0; !Eeprom::is_present(); i++) {
      if (i == 20) return twi::Result::Timeout;
      _delay_ms(1);
    }
    address += count;
    bytes = bytes.subspan(count);
  }
  return twi::Result::Ok;
}

twi::Result eeprom_read(uint8_t address, std::span<uint8_t> bytes) {
  return Eeprom::read_registers(address, bytes);
}
// [recipe_24c02]

// [recipe_24c256]
// 24C32 and bigger: the address has two bytes.
twi::Result big_eeprom_read(uint16_t address, std::span<uint8_t> bytes) {
  return Bus::write_read(0x50, std::array{uint8_t(address >> 8), uint8_t(address)}, bytes);
}
// [recipe_24c256]

// [recipe_bh1750]
// A light sensor.  0x23, or 0x5C if ADDR is high
constexpr uint8_t bh1750 = 0x23;

// Measures continuously.  The first result is ready after 180 ms.
twi::Result light_start() { return Bus::write(bh1750, std::array<uint8_t, 1>{0x10}); }

// In lux.
std::optional<uint16_t> light_read() {
  uint8_t b[2];
  if (Bus::read(bh1750, b) != twi::Result::Ok) return {};
  return uint16_t(b[0] << 8 | b[1]) * 5ul / 6;
}
// [recipe_bh1750]

// [recipe_ads1115]
// 4 analog inputs with 16 bits.  0x48 - 0x4B
typedef twi::Device<Bus, 0x48> Ads1115;

// Measures the voltage between an input (0 - 3) and GND once, in 1/8 mV.  It must
// not be higher than Vcc of the chip.
std::optional<int16_t> ads1115_read(uint8_t input) {
  // Start, input, up to 4.096 V, single measurement, 128 per second, no comparator
  const uint16_t config = 0x8000 | (0b100 | input) << 12 | 0b001 << 9 | 1 << 8 | 0b100 << 5 | 0b11;
  if (Ads1115::write_register<uint16_t>(1, config) != twi::Result::Ok) return {};
  for (uint8_t i = 0; i < 20; i++) {
    _delay_ms(1);
    const auto status = Ads1115::read_register<uint16_t>(1);
    if (!status) return {};
    if (*status & 0x8000) return Ads1115::read_register<int16_t>(0);
  }
  return {};
}
// [recipe_ads1115]

// [recipe_mcp4725]
// An analog output with 12 bits: 0 is 0 V, 4095 is nearly Vcc.  0x60 - 0x67
twi::Result dac_write(uint16_t value) {
  return Bus::write(0x60, std::array{uint8_t(value >> 8 & 0xF), uint8_t(value)});
}
// [recipe_mcp4725]

// [recipe_ina219]
// Voltage (up to 26 V) and current.  0x40 - 0x4F
typedef twi::Device<Bus, 0x40> Ina219;

// In mV.
std::optional<uint16_t> ina219_voltage() {
  const auto value = Ina219::read_register<uint16_t>(2);
  if (!value) return {};
  return (*value >> 3) * 4;
}

// In 1/10 mA with a resistor of 0.1 ohm (R100), up to 3.2 A.
std::optional<int16_t> ina219_current() {
  return Ina219::read_register<int16_t>(1);  // The voltage of the resistor in 10 uV
}
// [recipe_ina219]

// [recipe_mpu6050]
// Acceleration and rotation.  0x68, or 0x69 if AD0 is high
typedef twi::Device<Bus, 0x68> Mpu6050;

struct Motion {
  // Big endian.  16384 is 1 g.  131 is 1 degree per second.
  int16_t x, y, z, temperature, rotation_x, rotation_y, rotation_z;
};

twi::Result mpu6050_init() { return Mpu6050::write_register(0x6B, 0); }  // It sleeps after power on.

std::optional<Motion> mpu6050_read() {
  std::array<uint8_t, sizeof(Motion)> b;
  if (Mpu6050::read_registers(0x3B, b) != twi::Result::Ok) return {};
  for (uint8_t i = 0; i < sizeof(b); i += 2) std::swap(b[i], b[i + 1]);
  return std::bit_cast<Motion>(b);
}

// In 1/10 °C.
int16_t mpu6050_temperature(const Motion& m) { return m.temperature / 34 + 365; }
// [recipe_mpu6050]

// [recipe_lcd]
// A text display (HD44780) with a "backpack": a PCF8574.  Usually 0x27 or 0x3F
struct I2cLcd {
  static constexpr uint8_t address = 0x27;
  // P4 - P7 are the data pins D4 - D7.
  enum : uint8_t { RegisterSelect = 1, Enable = 4, Light = 8 };

  static void send_nibble(uint8_t nibble, uint8_t rs) {
    const uint8_t pins = nibble << 4 | Light | rs;
    // The display reads the pins when enable changes to low.
    (void) Bus::write(address, std::array{uint8_t(pins | Enable), pins});
    _delay_us(50);
  }
  static void send(uint8_t c, uint8_t rs) {
    send_nibble(c >> 4, rs);
    send_nibble(c & 0xF, rs);
  }
  static void put(char c) { send(c, RegisterSelect); }

  static void init() {
    _delay_ms(50);
    for (const uint8_t nibble : {3, 3, 3, 2}) {
      send_nibble(nibble, 0);
      _delay_ms(5);
    }
    for (const uint8_t command : {0x28, 0x06, 0x0C}) send(command, 0);  // 2 rows, on
    clear();
  }
  static void clear() {
    send(0x01, 0);
    _delay_ms(2);
  }
  static void move_to(uint8_t column, uint8_t row) { send(0x80 | row << 6 | column, 0); }
  static void print(auto... values) { (text::print<put>(values), ...); }
};
// [recipe_lcd]

#ifndef TEST_RECIPES
int main() {
  Bus::init();
  I2cLcd::init();
  I2cLcd::print(light_read().value_or(0), " lux");
  bool ok = expander_write(0xFF) == twi::Result::Ok && mcp23017_init(0xFF00) == twi::Result::Ok &&
            mcp23017_write(1) == twi::Result::Ok && mpu6050_init() == twi::Result::Ok &&
            light_start() == twi::Result::Ok && dac_write(2048) == twi::Result::Ok;
  uint8_t bytes[2] = {expander_read().value_or(0), uint8_t(mcp23017_read().value_or(0))};
  ok = ok && eeprom_write(0, bytes) == twi::Result::Ok && eeprom_read(0, bytes) == twi::Result::Ok &&
       big_eeprom_read(0, bytes) == twi::Result::Ok;
  const auto motion = mpu6050_read();
  return ok + (motion ? mpu6050_temperature(*motion) : 0) + ina219_voltage().value_or(0) +
         ina219_current().value_or(0) + ads1115_read(0).value_or(0) + lm75_temperature().value_or(0);
}
#endif
