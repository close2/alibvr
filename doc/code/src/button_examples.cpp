#define F_CPU 8000000

#include "buttons.h"
#include "timers.h"
#include "uart.h"

using namespace alibvr;

// [button_repeat]
// Keep the button pressed to change the brightness quickly.
typedef timers::Timer<2, timers::Config{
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
// [button_repeat]

// [button_matrix]
typedef uart::Uart<uart::Config{}> Serial;

void on_key(uint8_t row, uint8_t column, bool is_pressed) {
  static constexpr char keys[4][4] = {"123", "456", "789", "*0#"};
  if (is_pressed) Serial::write(keys[row][column]);
}

typedef buttons::Matrix<
  buttons::MatrixConfig{.on_change = on_key},
  buttons::Rows<PIN_B0, PIN_B1, PIN_B2, PIN_B3>,
  buttons::Columns<PIN_C0, PIN_C1, PIN_C2>
> Keypad;
// [button_matrix]

// [button_register]
ALIBVR_BUTTONS(Up, Down, Keypad);
// [button_register]

int main() {
  Pwm::init();
  Serial::init();
  Up::init();
  Down::init();
  Keypad::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
