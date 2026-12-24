# Recipes for I2C chips

Many chips only need a few lines, and don't have their own driver.  Copy what you need.
All recipes are in one file:
[i2c_recipes.cpp](doc/code/src/i2c_recipes.cpp)

They use the [twi driver](README_TWI.md) and this bus:

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_bus -->
```C++
using namespace alibvr;

// The PCF8574 doesn't allow more than 100 kHz.  With 1 MHz the avr isn't fast enough.
typedef twi::Master<{.frequency = std::min<uint32_t>(100000, F_CPU / 16)}> Bus;
```
<!-- end snippet -->

Call `Bus::init();` first.  The PCF8574 doesn't support more than 100 kHz.

There is only one bus, and all devices share its frequency: it must be the one of the slowest
chip.  Only use one `Bus` type in your program, also for the drivers of alibvr.

| Chip | |
| ---- | - |
| [PCF8574](#pcf8574-8-additional-pins) | 8 additional pins |
| [MCP23017](#mcp23017-16-additional-pins) | 16 additional pins |
| [LM75](#lm75-temperature) | Temperature |
| [24C02, 24C256](#24c02-eeprom) | Eeprom |
| [BH1750](#bh1750-light) | Light |
| [ADS1115](#ads1115-analog-inputs) | Analog inputs with 16 bits |
| [MCP4725](#mcp4725-analog-output) | Analog output with 12 bits |
| [INA219](#ina219-current) | Voltage and current |
| [MPU6050](#mpu6050-acceleration) | Acceleration and rotation |
| [LCD](#lcd-with-backpack) | Text display with a PCF8574 |

There are drivers for [oled displays](README_SSD1306.md), the
[DS3231 clock](README_DS3231.md) and the
[BME280](README_BME280.md) (temperature, pressure and humidity).

The addresses are those without the read / write bit.  If there is no answer,
[print the addresses of all devices](README_TWI.md).


## PCF8574: 8 additional pins

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_pcf8574 -->
```C++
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
```
<!-- end snippet -->

There is no register for the direction: write 1 to all inputs.  A led must be connected
between the pin and Vcc, because a high output only supplies 0.1 mA.


## MCP23017: 16 additional pins

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_mcp23017 -->
```C++
// 16 additional pins.  0x20 - 0x27.  The lower byte is port A, the higher one port B.
typedef twi::Device<Bus, 0x20, std::endian::little> Mcp23017;

twi::Result mcp23017_init(uint16_t inputs) {
  const auto result = Mcp23017::write_register<uint16_t>(0x0C, inputs);  // pull ups
  if (result != twi::Result::Ok) return result;
  return Mcp23017::write_register<uint16_t>(0x00, inputs);  // 1: input, 0: output
}
twi::Result mcp23017_write(uint16_t pins) { return Mcp23017::write_register<uint16_t>(0x14, pins); }
std::optional<uint16_t> mcp23017_read() { return Mcp23017::read_register<uint16_t>(0x12); }
```
<!-- end snippet -->

The outputs are real ones (25 mA).  Newer datasheets only allow outputs for the pins A7
and B7.


## LM75: temperature

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_lm75 -->
```C++
typedef twi::Device<Bus, 0x48> Lm75;  // 0x48 - 0x4F

// In 1/10 °C.
std::optional<int16_t> lm75_temperature() {
  const auto value = Lm75::read_register<int16_t>(0);
  if (!value) return {};
  return (*value >> 7) * 5;  // The upper 9 bits are the temperature in 1/2 °C.
}
```
<!-- end snippet -->

The LM75A and TMP75 have more bits: `*value >> 5` is the temperature in 1/8 °C.


## 24C02: eeprom

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_24c02 -->
```C++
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
```
<!-- end snippet -->

| Chip | Bytes | `page_size` | Address |
| ---- | ----- | ----------- | ------- |
| 24C02 | 256 | 8 | 1 byte |
| 24C32, 24C64 | 4096, 8192 | 32 | 2 bytes |
| 24C128, 24C256 | 16384, 32768 | 64 | 2 bytes |
| 24C512 | 65536 | 128 | 2 bytes |

24C04, 24C08 and 24C16 aren't possible with those functions:  they use some bits of the I2C
address as address of the byte.

The address with two bytes:

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_24c256 -->
```C++
// 24C32 and bigger: the address has two bytes.
twi::Result big_eeprom_read(uint16_t address, std::span<uint8_t> bytes) {
  return Bus::write_read(0x50, std::array{uint8_t(address >> 8), uint8_t(address)}, bytes);
}
```
<!-- end snippet -->


## BH1750: light

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_bh1750 -->
```C++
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
```
<!-- end snippet -->


## ADS1115: analog inputs

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_ads1115 -->
```C++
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
```
<!-- end snippet -->

`0b001` is the range:  `0b010` is 2.048 V (1/16 mV), `0b011` 1.024 V, `0b100` 0.512 V and
`0b101` 0.256 V (1/128 mV).


## MCP4725: analog output

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_mcp4725 -->
```C++
// An analog output with 12 bits: 0 is 0 V, 4095 is nearly Vcc.  0x60 - 0x67
twi::Result dac_write(uint16_t value) {
  return Bus::write(0x60, std::array{uint8_t(value >> 8 & 0xF), uint8_t(value)});
}
```
<!-- end snippet -->

The address depends on the version of the chip.  0x60 and 0x62 are common.


## INA219: current

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_ina219 -->
```C++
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
```
<!-- end snippet -->

These are the settings after power on.  No other registers are necessary.


## MPU6050: acceleration

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_mpu6050 -->
```C++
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
```
<!-- end snippet -->

The range after power on is ±2 g and ±250 degrees per second.


## LCD with backpack

Displays with an HD44780 are often sold with a small board, which contains a PCF8574.
[lcd.h](README_LCD.md) can't be used for them.  This is a small replacement for 2 rows:

<!-- snippet: doc/code/src/i2c_recipes.cpp recipe_lcd -->
```C++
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
```
<!-- end snippet -->


## What was tested?

The eeprom recipe is tested with the simulated 24C02 of simavr.  All others are only
tested with fake chips, which return fixed bytes: this verifies the calculations and what
is sent, but not whether I have understood the datasheet.  Nothing has been tested with real
chips, and `big_eeprom_read` is only compiled.
