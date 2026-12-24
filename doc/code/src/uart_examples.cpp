#define F_CPU 8000000

#include "adc.h"
#include "tasks.h"
#include "uart.h"

using namespace alibvr;

// «UART_TASK»
// Turns an led on or off, as soon as '1' or '0' is received.
void on_byte(uint8_t c) {
  if (c == '1') PIN_C1::PORT = 1;
  if (c == '0') PIN_C1::PORT = 0;
}

volatile uint8_t errors = 0;

typedef uart::Uart<uart::Config{
  .baud = 38400,
  .tx_buffer = 40,
  .parity = uart::Parity::Even,
  .rx_task = on_byte,
  .error_task = [](uart::Error) { errors = errors + 1; }
}> Serial;
ALIBVR_UART(Serial);
/*¤*/

typedef adc::Adc<adc::Ref::AVcc, PIN_ADC0> Adc;

// «UART_SLEEP»
// The avr sleeps while the bytes are sent.
ALIBVR_SLEEP_IF_IDLE();

uint32_t report(uint32_t) {
  Serial::print("adc: "_flash, Adc::adc_10bit(), " errors: 0x"_flash, text::Hex(uint8_t(errors)), '\n');
  return clock::ms_to_units<1000>();
}
ALIBVR_TASK(report);
/*¤*/

void print_examples() {
  const uint16_t mv = 4870;
  // «UART_PRINT[^  ,]»
  Serial::print("Voltage: "_flash, mv, " mV, 0x"_flash, text::Hex(mv), '\n');
  /*¤*/
}

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Adc::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
