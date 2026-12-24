// The recipes of README_I2C_RECIPES.md: the eeprom, the numbers of registers and the
// conversion of values.
#include "check.h"
#define TEST_RECIPES
#include "../../doc/code/src/i2c_recipes.cpp"

int main() {
  check::begin();
  Bus::init();

  // The simulator contains a 24C02
  uint8_t bytes[21];
  for (uint8_t i = 0; i < sizeof(bytes); i++) bytes[i] = i + 1;
  check::equal("eeprom: write", eeprom_write(0x15, bytes) == twi::Result::Ok, true);
  for (uint8_t& c : bytes) c = 0;
  check::equal("eeprom: read", eeprom_read(0x15, bytes) == twi::Result::Ok, true);
  bool ok = true;
  for (uint8_t i = 0; i < sizeof(bytes); i++) ok = ok && bytes[i] == i + 1;
  check::equal("eeprom: the same", ok, true);

  puts("TWI 20 0");
  check::equal("pcf8574", expander_write(0xF0) == twi::Result::Ok, true);
  puts("TWI 20 SENT = F0");
  puts("TWI 20 READ 0 = A5");
  check::equal("pcf8574 read", expander_read().value_or(0), 0xA5);

  // At the same address
  check::equal("mcp23017", mcp23017_init(0xF00F) == twi::Result::Ok && mcp23017_write(0x0120) == twi::Result::Ok, true);
  puts("TWI 20 SENT = 0C 0F F0 00 0F F0 14 20 01");
  puts("TWI 20 READ 0 = 34 12");
  check::equal("mcp23017 read", *mcp23017_read(), 0x1234);
  puts("TWI 20 SENT = 12");

  puts("TWI 48 2");
  puts("TWI 48 READ 0 = 19 80");
  check::equal("lm75", *lm75_temperature(), 255);
  puts("TWI 48 READ 0 = E7 00");
  check::equal("lm75: negative", *lm75_temperature() == -250, true);
  puts("TWI 48 SENT = 00 00");

  // At the same address
  puts("TWI 48 READ 0 = 64 00");
  puts("TWI 48 READ 1 = 80 00");
  check::equal("ads1115", *ads1115_read(2), 3200 * 8);
  puts("TWI 48 SENT = 01 E3 83 01 00");
  puts("TWI 48 READ 1 = 00 00");
  check::equal("ads1115: not ready", ads1115_read(0).has_value(), false);

  puts("TWI 23 0");
  check::equal("bh1750", light_start() == twi::Result::Ok, true);
  puts("TWI 23 SENT = 10");
  puts("TWI 23 READ 0 = 83 90");  // The example of the datasheet: 28067 lx
  check::equal("bh1750: lux", *light_read(), 28066);

  puts("TWI 60 0");
  check::equal("mcp4725", dac_write(0xABC) == twi::Result::Ok, true);
  puts("TWI 60 SENT = 0A BC");

  puts("TWI 40 2");
  puts("TWI 40 READ 1 = FF 9C");
  puts("TWI 40 READ 2 = 5D C2");  // 12 V, bit 1: finished
  check::equal("ina219: voltage", *ina219_voltage(), 12000);
  check::equal("ina219: current", *ina219_current() == -100, true);

  puts("TWI 68 1");
  check::equal("mpu6050", mpu6050_init() == twi::Result::Ok, true);
  puts("TWI 68 SENT = 6B 00");
  puts("TWI 68 READ 3B = 40 00 C0 00 00 01 F2 E0 00 83 FF 7D 00 00");
  const auto motion = mpu6050_read();
  check::equal("mpu6050: acceleration", motion->x == 16384 && motion->y == -16384 && motion->z == 1, true);
  check::equal("mpu6050: rotation", motion->rotation_x == 131 && motion->rotation_y == -131, true);
  check::equal("mpu6050: temperature", mpu6050_temperature(*motion), 267);  // -3360 / 340 + 36.53 = 26.65

  puts("TWI 27 0");
  I2cLcd::init();
  I2cLcd::move_to(3, 1);
  I2cLcd::print("Hello ", 42);
  puts("TWI 27 TEXT = Hello 42");
  check::end();
}
