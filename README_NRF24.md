# nRF24L01+ (2.4 GHz radio)

Sends and receives packets with up to 32 bytes:

<!-- snippet: doc/code/src/example_nrf24.cpp nrf24_ex -->
```C++
using namespace alibvr;

typedef nrf24::Radio<{
  .ce = PIN_B0(),
  .select = PIN_B1(),
  .address = 0x7365726901,  // The other avr has the address 0x7365726902
  .channel = 90
}> Radio;

typedef uart::Uart<{}> Serial;

struct Measurement {
  uint8_t sensor;
  int16_t temperature;
};

int main() {
  Serial::init();
  Radio::init();
  if (!Radio::is_connected()) Serial::print("no radio\r\n");
  Radio::listen();

  uint32_t last = clock::Clock;
  for (;;) {
    if (const auto m = Radio::receive<Measurement>()) {
      Serial::print("sensor ", m->sensor, ": ", m->temperature, "\r\n");
    }
    if (clock::duration_passed(last, clock::ms_to_units<2000>())) {
      last = clock::Clock;
      const Measurement m{.sensor = 1, .temperature = 215};
      if (Radio::send(0x7365726902, m) != nrf24::Result::Ok) Serial::print("not received\r\n");
    }
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The radio does most of the work: it adds a checksum, acknowledges packets, and sends them
again if there was no answer.


## Wiring

| Radio | Avr |
| ----- | --- |
| VCC | **3.3 V.  5 V destroys the radio.** |
| GND | GND |
| CE | any pin: `.ce` |
| CSN | any pin: `.select` |
| MOSI, MISO, SCK | `PIN_MOSI` (11), `PIN_MISO` (12), `PIN_SCK` (13) |
| IRQ | optional, any pin: `.irq` |

* The inputs of the radio accept 5 V, so an avr with 5 V doesn't need a level shifter.
* Solder a capacitor (10 - 100 µF) between VCC and GND of the module.  Without it, sending
  often fails, because the current changes very fast.
* The 3.3 V pin of many Arduinos is too weak for modules with an amplifier (PA + LNA).
* Many cheap modules contain a clone.  Some don't work with 250 kbit/s, others need more
  time to start.  `init()` waits 5 ms instead of 1.5 ms, and also supports the ones which
  must be unlocked before they accept packets with different sizes.
* `is_connected()` tells you if the wires are correct.


## Settings

<!-- snippet: src/nrf24.h nrf24_enums nrf24_config -->
```C++
/// @brief Slower is better: the range is longer.
enum class DataRate : uint8_t { Kbit250, Mbit1, Mbit2 };

/// @brief In dBm.  0 dBm is 1 mW.
enum class Power : uint8_t { Minus18, Minus12, Minus6, Max0 };
// ...
struct Config {
  AnyPin ce;
  AnyPin select;  // CSN
  /// @brief Optional.  is_available() doesn't have to ask the radio.
  AnyPin irq = {};

  /// @brief The own address.  Not necessary if you only send.
  uint64_t address = 0;
  /// @brief The radio can have 4 more addresses.  They only have a different last byte.
  /// 0: not used.
  std::array<uint8_t, 4> more_addresses = {};
  /// @brief In bytes, 3 - 5.
  uint8_t address_width = 5;

  // Those settings must be the same for both sides:

  /// @brief 0 - 125.  The frequency is 2400 + channel MHz.
  uint8_t channel = 76;
  DataRate data_rate = DataRate::Mbit1;
  /// @brief 1 - 32 bytes.  0: every packet may have a different size.
  uint8_t payload_size = 0;
  bool auto_ack = true;

  Power power = Power::Max0;
  /// @brief How often a packet is sent again, if there is no answer (0 - 15).
  uint8_t retries = 15;
  /// @brief The time between two tries: 250 - 4000, in steps of 250.  Use different
  /// values if several devices send at the same time.
  uint16_t retry_delay_us = 1500;

  uint32_t spi_frequency = 4000000;
};
```
<!-- end snippet -->

The channel decides about the frequency, and Wi-Fi uses the same ones.  In most countries
only 0 - 83 are allowed.

Other libraries use the same radio settings, but you have to find out their defaults.
Often packets have a fixed size:

<!-- snippet: doc/code/src/nrf24_examples.cpp nrf24_fixed -->
```C++
// Many old programs use packets with a fixed size.
typedef nrf24::Radio<{
  .ce = PIN_B0(),
  .select = PIN_B1(),
  .data_rate = nrf24::DataRate::Kbit250,  // The longest range
  .payload_size = 8
}> Transmitter;
```
<!-- end snippet -->


## Sending

`send(address, value)` accepts numbers and structs, `send(address, bytes)` an array with 1 -
32 bytes.  It waits until the packet has been acknowledged:

<!-- snippet: src/nrf24.h nrf24_result -->
```C++
enum class [[nodiscard]] Result : uint8_t {
  Ok,
  /// @brief Nobody has acknowledged the packet.  It might have been received anyway, if
  /// only the answer was lost.
  NoAck,
  /// @brief 0, more than 32 bytes, or more than payload_size.
  WrongSize,
  /// @brief The radio doesn't answer.  Usually something is wrong with the wires.
  Timeout
};
```
<!-- end snippet -->

If nobody answers this takes up to 30 ms with the default settings (`retries` *
`retry_delay_us`).  Without `auto_ack` the result is `Ok` as soon as the packet has been
sent.

Different programs on both sides must use the same struct.  On an avr there are no gaps in
a struct, on other processors use `__attribute__((packed))`.


## Receiving

After `listen()` the radio stores up to 3 packets.  If there are more, they aren't
acknowledged.  `send()` can be used at any time, the radio continues to listen afterwards.

* `receive<type>()` returns the next packet as a number or a struct.  Packets with another
  size are ignored.
* `receive(bytes)` stores the packet in an array, and returns this struct:

<!-- snippet: src/nrf24.h nrf24_packet -->
```C++
struct Packet {
  /// @brief The number of bytes.
  uint8_t size;
  /// @brief 1: Config::address, 2 - 5: Config::more_addresses
  uint8_t pipe;
};
```
<!-- end snippet -->

Both return nothing if there is no packet.  They don't wait.

A radio can have up to 5 addresses, for instance one for every sender:

<!-- snippet: doc/code/src/nrf24_examples.cpp nrf24_addresses -->
```C++
typedef nrf24::Radio<{
  .ce = PIN_B0(),
  .select = PIN_B1(),
  .irq = PIN_D2(),
  .address = 0xA0B0C0D001,
  .more_addresses = {0x02, 0x03}  // 0xA0B0C0D002 and 0xA0B0C0D003
}> Radio;

void toggle_leds() {
  uint8_t bytes[32];
  while (const auto packet = Radio::receive(bytes)) {
    // packet->size is the number of bytes
    if (packet->pipe == 1) PIN_C0::toggle();
    if (packet->pipe == 2) PIN_C1::toggle();
    if (packet->pipe == 3) PIN_C2::toggle();
  }
}
```
<!-- end snippet -->

The packets are neither encrypted, nor protected against copies:  don't use them to open
your door.


## Saving power

| State | Current |
| ----- | ------- |
| `listen()` | 13 mA |
| `stop_listening()` | 26 µA |
| `turn_off()` | 1 µA |

`turn_on()` takes 5 ms.  All settings are kept, and the radio listens again if it did so before.

With the irq pin the avr can sleep until there is a packet:

<!-- snippet: doc/code/src/nrf24_examples.cpp nrf24_sleep -->
```C++
// The irq pin of the radio is low as long as there is a new packet.
void wake_up();
typedef pin_irqs::External<PIN_D2, pin_irqs::Edge::Low, wake_up> RadioIrq;
ALIBVR_PIN_IRQ(RadioIrq);
void wake_up() {
  RadioIrq::disable();
  sleep_disable();  // If the packet is faster than sleep_cpu(), don't sleep at all.
}

void sleep_until_packet() {
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  sleep_enable();
  RadioIrq::enable();
  sleep_cpu();
}
```
<!-- end snippet -->


## What was tested?

Sending, receiving, lost packets, wrong wires and radios which have to be unlocked, with a
simulated radio, which also verifies the timing and all commands.  The numbers of registers,
bits and commands were compared with the RF24 library.  Nothing has been tested on a real avr, or with a real radio.
