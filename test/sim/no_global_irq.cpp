// FLAGS: -DALIBVR_NO_GLOBAL_IRQ
#include "check.h"
#include "adc.h"
#include "buttons.h"
#include "pin_irqs.h"
#include "servo.h"
#include "timers.h"
#include "uart.h"

// The program decides when global irqs are turned on.
using namespace alibvr;

typedef uart::Uart<{.baud = F_CPU / 16 / 26, .tx_buffer = 10, .rx_buffer = 8, .max_baud_error = 1000}> Serial;
ALIBVR_UART(Serial);
typedef servo::Servos<{}, PIN_B1> Servos;
ALIBVR_SERVOS(Servos);
volatile uint16_t ticks;
typedef timers::Timer<2, {.mode = timers::Mode::Ctc, .frequency = 1000, .task_a = [] { ticks = ticks + 1; }}> Ticker;
ALIBVR_TIMER(Ticker);
typedef pin_irqs::External<PIN_INT0, pin_irqs::Edge::Falling, [] {}> External;
ALIBVR_PIN_IRQ(External);
typedef pin_irqs::Change<[] {}, PIN_D3> Change;
ALIBVR_PIN_IRQ(Change);
typedef buttons::Button<PIN_D4, {.on_press = [] {}}> Button;
ALIBVR_BUTTONS(Button);
typedef adc::Adc<{.input = PIN_ADC0(), .task = [](uint16_t) {}}> Adc;
ALIBVR_ADC(Adc);
typedef adc::Adc<{.input = PIN_ADC0(), .global_irq = adc::GlobalIrq::TurnOn}> TurnOn;

template <typename T>
bool is_off() {
  T::init();
  return !(SREG & _BV(SREG_I));
}

int main() {
  const bool at_start = SREG & _BV(SREG_I);
  const bool ok = is_off<Serial>() && is_off<Servos>() && is_off<Ticker>() && is_off<Button>() && is_off<Adc>();
  External::enable();
  Change::enable();
  const bool pins = SREG & _BV(SREG_I);
  Adc::turn_off();
  check::begin();
  check::equal("off at the start", at_start, false);
  check::equal("no init() turns them on", ok, true);
  check::equal("pin irqs", pins, false);
  const uint16_t before = clock::Clock;
  __builtin_avr_delay_cycles(F_CPU / 100);
  check::equal("nothing is executed", ticks, 0);
  sei();
  __builtin_avr_delay_cycles(F_CPU / 100);
  cli();
  check::equal("the timer is running", ticks >= 10 && ticks <= 12, true);
  check::equal("the clock is running", uint16_t(uint16_t(clock::Clock) - before) > 100, true);
  ALIBVR_EXEC_TASKS();
  TurnOn::init();
  check::equal("the adc has its own setting", bool(SREG & _BV(SREG_I)), true);
  check::end();
}
ALIBVR_IRQS();
