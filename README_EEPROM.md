# Eeprom

Values which are still there after the power was turned off:

<!-- snippet: doc/code/src/example_eeprom.cpp eeprom_ex -->
```C++
using namespace alibvr;

struct Settings {
  uint8_t brightness = 100;
  uint16_t delay_ms = 500;
};
typedef eeprom::Variable<Settings> Stored;

int main() {
  Settings settings = Stored::load().value_or(Settings{});
  settings.brightness += 10;
  Stored::save(settings);
}
```
<!-- end snippet -->

`load()` returns a `std::optional`: either the value, or nothing if

* nothing has ever been stored,
* the eeprom contains something from another program,
* or the power was turned off in the middle of `save()`.

This is possible because a checksum (2 bytes) is stored together with the value.
`value_or` replaces a missing value with a default.


## More than one value

<!-- snippet: doc/code/src/eeprom_examples.cpp eeprom_more -->
```C++
struct Settings {
  uint8_t brightness;
  uint16_t delay_ms;
};
typedef eeprom::Variable<Settings, 0, 2> Stored;  // Version 2 of this struct
typedef eeprom::Variable<uint32_t, Stored::end> OperatingHours;

void one_hour_has_passed() {
  OperatingHours::save(OperatingHours::load().value_or(0) + 1);
}
```
<!-- end snippet -->

The template arguments of `Variable` are:

1. The type.  Everything without pointers and constructors for copying is possible: numbers,
   structs, arrays inside of structs.
2. The address.  `end` of the previous variable is the first free one.
3. A version.  Increase it if you change the struct.  Otherwise your new program would
   misinterpret the old bytes.


## Rules

* Every byte survives 100'000 changes.  Bytes which haven't changed aren't written.  Saving
  a counter every second destroys the eeprom in about one day.
* Changing a byte needs 3.4 ms.  `save()` waits until it is finished.
* Don't use it in an irq handler, if your program uses it as well.


## What was tested?

Everything on this page is tested in the simulator.  Nothing has been tested on a real avr
yet.
