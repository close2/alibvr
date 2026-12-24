#define F_CPU 8000000

#include "decimal.h"
#include "ds18b20.h"
#include "uart.h"

using namespace alibvr;

typedef uart::Uart<{}> Serial;

// [onewire_parasite]
typedef onewire::Bus<PIN_D4, {.parasite_power = true}> Bus;
// [onewire_parasite]

// [onewire_search]
void print_all_devices() {
  Bus::Search search;
  while (const auto address = search.next()) {
    for (const uint8_t c : address->bytes) Serial::print(text::Hex(c), ' ');
    Serial::print(ds18b20::Sensors<Bus>::is_sensor(*address) ? "DS18B20\r\n" : "\r\n");
  }
  if (search.result() != onewire::Result::Ok) Serial::print("error\r\n");
}
// [onewire_search]

// [ds18b20_many]
typedef ds18b20::Sensors<Bus, ds18b20::Resolution::Bits10> Sensors;

constexpr onewire::Address inside{0x28, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x56};
constexpr onewire::Address outside{0x28, 0x11, 0x22, 0x33, 0x44, 0x55, 0x67, 0x08};

bool is_warmer_outside() {
  if (Sensors::start() != onewire::Result::Ok) return false;  // all at once
  while (!Sensors::is_finished());
  const auto a = Sensors::read(inside);
  const auto b = Sensors::read(outside);
  return a && b && *b > *a;
}
// [ds18b20_many]

// [onewire_raw]
// A switch (DS2413).  Sends the new state, the inverted state, and reads the answer.
bool set_switch(const onewire::Address& address, uint8_t state) {
  if (Bus::select(address) != onewire::Result::Ok) return false;
  Bus::write(0x5A);
  Bus::write(state);
  Bus::write(~state);
  return Bus::read() == 0xAA;
}
// [onewire_raw]

int main() {
  Bus::init();
  Serial::init();
  print_all_devices();
  // [decimal_print]
  Serial::print(text::decimal<1>(215), "\r\n");  // 21.5
  Serial::print(text::decimal<2>(-5), "\r\n");   // -0.05
  // [decimal_print]
  for (;;) {
    if (is_warmer_outside()) set_switch({0x3A}, 0xFE);
  }
}
ALIBVR_IRQS();
