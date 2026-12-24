# Buttons and keypads

<!-- snippet: doc/code/src/example_button.cpp button_ex -->
```C++
using namespace alibvr;
using namespace alibvr::buttons;

typedef PIN_DIP_28 Led;

// The button connects the pin with GND.
typedef Button<PIN_DIP_4, {
  .on_click = [] { Led::toggle(); },
  .on_long_press = [] { Led::PORT = 0; }
}> OnOff;
ALIBVR_BUTTONS(OnOff);

int main() {
  Led::DDR = ports::DataDirection::Output;
  OnOff::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
```
<!-- end snippet -->

The contacts of a button bounce: pressing it once creates many short pulses.
All pins are therefore read every 5 ms, and a button must have the same state for
`debounce_ms` before anything happens.

`buttons.h` uses the [system clock](README_CLOCK.md) and
[tasks](README_TASKS.md).  No irqs or timers are needed for the buttons
themselves.  All your functions are executed by `ALIBVR_EXEC_TASKS`, and not in
an irq handler: you may do whatever you want, and don't need `volatile`.


## Settings

Only list those you want to change, in this order:

<!-- snippet: src/buttons.h button_config -->
```C++
enum class Connection : uint8_t {
  /// @brief Between pin and GND.  The internal pull up is used.
  ToGround,
  /// @brief Between pin and GND, with an external pull up resistor.
  ToGroundWithResistor,
  /// @brief Between pin and VCC.  Needs an external pull down resistor.
  ToVcc
};

/// @brief All settings of a button.
struct Config {
  Connection connection = Connection::ToGround;

  /// @brief All tasks are executed by ALIBVR_EXEC_TASKS, not in an irq handler.
  Task on_press = nullptr;
  Task on_release = nullptr;
  /// @brief The button has been released before long_press_ms.
  Task on_click = nullptr;
  /// @brief The button has been pressed for long_press_ms.
  Task on_long_press = nullptr;

  /// @brief The input must be stable for this time.
  uint16_t debounce_ms = 20;
  uint16_t long_press_ms = 500;
  /// @brief If not 0, on_long_press is executed again and again.
  uint16_t repeat_ms = 0;
};
```
<!-- end snippet -->

`is_pressed()` returns the current state (without bouncing).

`on_click` and `on_long_press` belong together: a button has either been clicked
or was pressed for a long time.  `on_press` and `on_release` are always
executed.

You may use the same function for more than one setting:

<!-- snippet: doc/code/src/button_examples.cpp button_repeat -->
```C++
// Keep the button pressed to change the brightness quickly.
typedef timers::Timer<2, {
  .mode = timers::Mode::FastPwm,
  .output_b = timers::Output::NonInverting
}> Pwm;

template <int8_t step>
void change_brightness() { Pwm::B::set(Pwm::B::get() + step); }

template <int8_t step>
inline constexpr buttons::Config config{
  .on_press = change_brightness<step>,
  .on_long_press = change_brightness<step>,
  .long_press_ms = 400,
  .repeat_ms = 50
};

typedef buttons::Button<PIN_D4, config<8>> Up;
typedef buttons::Button<PIN_D5, config<-8>> Down;
```
<!-- end snippet -->


## Keypads

If there are many buttons, connect them as a matrix.  12 buttons need 7 pins:

<!-- snippet: doc/code/src/button_examples.cpp button_matrix -->
```C++
typedef uart::Uart<{}> Serial;

void on_key(uint8_t row, uint8_t column, bool is_pressed) {
  static constexpr char keys[4][4] = {"123", "456", "789", "*0#"};
  if (is_pressed) Serial::write(keys[row][column]);
}

typedef buttons::Matrix<
  {.on_change = on_key},
  buttons::Rows<PIN_B0, PIN_B1, PIN_B2, PIN_B3>,
  buttons::Columns<PIN_C0, PIN_C1, PIN_C2>
> Keypad;
```
<!-- end snippet -->

The rows are switched to GND one after the other, the internal pull ups of the
columns are used.  No other parts are necessary.  But without a diode for every
button only two buttons can be pressed at the same time: with three a fourth one
might appear.

<!-- snippet: src/buttons.h matrix_config -->
```C++
struct MatrixConfig {
  /// @brief Executed if a button is pressed or released.
  void (*on_change)(uint8_t row, uint8_t column, bool is_pressed) = nullptr;
  /// @brief How long it takes, until the inputs are stable after another row
  /// has been selected.  Increase it if the cables are long.
  uint8_t settle_us = 5;
};
```
<!-- end snippet -->


## Registration

All buttons and matrices are registered together, above `ALIBVR_EXEC_TASKS`:

<!-- snippet: doc/code/src/button_examples.cpp button_register -->
```C++
ALIBVR_BUTTONS(Up, Down, Keypad);
```
<!-- end snippet -->

If you call `init()` of a button which isn't registered, linking fails with
`undefined reference to ALIBVR_BUTTONS_is_missing_for_port_2_bit_4` (port 0
is B, 1 is C and 2 is D).


## Together with sleeping

Works with [`ALIBVR_SLEEP_IF_IDLE`](README_TASKS.md#sleeping): the avr wakes up
every 5 ms to read the pins.


## Rotary encoders

The push button of a [rotary encoder](README_ENCODER.md) is a normal button.


## What was tested?

Buttons and a keypad are tested in the simulator, including bouncing contacts.  Nothing has been tested on a real avr yet.
