# Infrared remote controls

Receives the codes of remote controls with the NEC protocol.  All the small remote
controls, which are sold together with receiver modules, use it, and many televisions:

<!-- snippet: doc/code/src/example_infrared.cpp infrared_ex -->
```C++
using namespace alibvr;

typedef uart::Uart<{}> Serial;
typedef infrared::Receiver<PIN_D4> Remote;
ALIBVR_INFRARED(Remote);

int main() {
  Serial::init();
  Remote::init();
  for (;;) {
    if (const auto code = Remote::read()) {
      if (code->is_repeat) Serial::print("...\r\n");
      else Serial::print(code->address, ": ", code->command, "\r\n");
    }
  }
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The receiver is a module with 3 pins, like the TSOP38238 or VS1838B.  Its output is low
while it receives light.  Any pin is possible.


## Receiving

<!-- snippet: src/infrared.h infrared_code -->
```C++
struct Code {
  /// @brief 8 bits, or 16 bits if the remote control uses extended addresses.
  uint16_t address = 0;
  uint8_t command = 0;
  /// @brief The button is still pressed.  Sent every 108 - 110 ms.
  bool is_repeat = false;

  constexpr bool operator==(const Code&) const = default;
};
```
<!-- end snippet -->

While a button is pressed, the remote control sends the code once, and then only "still
pressed" about 9 times per second.  `read()` returns the last code again, with
`is_repeat`.  Ignore those codes if a button should only do something once.

`read()` returns nothing if there is no new code.  Only one code is stored: call it at
least every 100 ms, or use a task.

<!-- snippet: doc/code/src/infrared_examples.cpp infrared_task -->
```C++
volatile uint8_t brightness = 0;

// Executed in the irq handler
void on_code(infrared::Code code) {
  if (code.address != 0) return;  // another remote control
  if (code.command == 0x18) brightness = brightness + 1;  // also while the button is pressed
  if (code.command == 0x45 && !code.is_repeat) PIN_B5::toggle();
}

typedef infrared::Receiver<PIN_D4, {.task = on_code}> Remote;
ALIBVR_INFRARED(Remote);
```
<!-- end snippet -->

<!-- snippet: src/infrared.h infrared_receiver_config -->
```C++
struct ReceiverConfig {
  /// @brief Executed in the irq handler for every code.  If it isn't set use read().
  void (*task)(Code) = nullptr;
  /// @brief The receiver module is connected with an additional transistor.
  bool inverted = false;
};
```
<!-- end snippet -->

Codes with errors are ignored.  After an error the repeat codes are ignored as well,
because nobody knows which button it was.

The receiver uses a [pin change irq](README_PIN_IRQS.md#change) and the
[system clock](README_CLOCK.md), and works with 1 MHz.  Times may be wrong by 19%.


## Addresses

The address is either a number from 0 to 255 or, if the remote control uses extended
addresses, a number with 16 bits.  There is no difference between the address 0x12 and the
extended address 0x0012.


## Sending

Connect an infrared led (with a transistor, or at least a resistor) with `PIN_OC2B`
(pin 3).  The led is on if the pin is high:

<!-- snippet: doc/code/src/infrared_examples.cpp infrared_send -->
```C++
typedef infrared::Sender<> Television;  // The led is connected with PIN_OC2B (3)

void louder() {
  Television::send(0x04, 0x02);
  // Behave as if the button was pressed for half a second.
  for (uint8_t i = 0; i < 4; i++) Television::send_repeat();
}
```
<!-- end snippet -->

`Timer2` creates the 38 kHz carrier, and can't be used for anything else.  Other
frequencies are possible: `Sender<{.frequency = 36000}>`.

* `send(address, command)` needs up to 80 ms.
* `send_repeat()` means that the button is still pressed.

Codes always start at least 110 ms apart, as required by the protocol:  both functions
first wait until 110 ms after the start of the last code.  Then they wait until everything
has been sent.  Irqs are still possible, but don't call the functions in an irq handler.


## What was tested?

The receiver was tested with simulated remote controls, which are up to 19% too slow or too
fast, with modules which make the pulses 200 µs longer or shorter, and with noise, wrong
and incomplete codes.  For the sender the carrier (frequency and pulse width) and all times
were measured in the simulator.  Nothing has been tested on a real avr yet.
