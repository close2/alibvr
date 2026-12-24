#define F_CPU 8000000

#include "buttons.h"
#include "encoder.h"
#include "uart.h"

using namespace alibvr;

typedef uart::Uart<{}> Serial;

// [encoder_menu]
// 0 follows after 11.
typedef encoder::Encoder<{.a = PIN_C0(), .b = PIN_C1(), .max = 11, .wrap = true}> Month;
// [encoder_menu]
ALIBVR_ENCODER(Month);

// [encoder_button]
volatile uint8_t frequency = 88;

// The push button of the encoder changes the size of the steps.
typedef buttons::Button<PIN_D2, {}> Button;
typedef encoder::Encoder<{.a = PIN_D3(), .b = PIN_D4(), .steps_per_click = 2}> Tuner;
ALIBVR_BUTTONS(Button);
ALIBVR_ENCODER(Tuner);

void tune(uint8_t) {
  if (const int8_t clicks = Tuner::clicks()) {
    frequency = frequency + clicks * (Button::is_pressed() ? 10 : 1);
    Serial::print(frequency, " MHz\r\n");
  }
}
ALIBVR_TASK(tune);
// [encoder_button]

// [encoder_on_click]
typedef encoder::Encoder<{
  .a = PIN_B0(), .b = PIN_B1(),
  .on_click = [](int8_t direction) { PIN_B5::PORT = direction == 1; }
}> Direction;
// [encoder_on_click]
ALIBVR_ENCODER(Direction);

int main() {
  Serial::init();
  Button::init();
  Tuner::init();
  Month::init();
  Direction::init();
  PIN_B5::DDR = ports::DataDirection::Output;
  Month::set_position(5);
  for (;;) {
    ALIBVR_EXEC_TASKS();
    if (Month::position() == 11) Serial::print("December\r\n");
  }
}
ALIBVR_IRQS();
