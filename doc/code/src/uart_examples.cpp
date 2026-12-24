#define F_CPU 8000000

#include "adc.h"
#include "tasks.h"
#include "uart.h"

using namespace alibvr;

// [uart_task]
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
// [uart_task]

typedef adc::Adc<adc::Ref::AVcc, PIN_ADC0> Adc;

// [uart_sleep]
// The avr sleeps while the bytes are sent.
ALIBVR_SLEEP_IF_IDLE();

uint32_t report(uint32_t) {
  Serial::print("adc: "_flash, Adc::adc_10bit(), " errors: 0x"_flash, text::Hex(uint8_t(errors)), '\n');
  return clock::ms_to_units<1000>();
}
ALIBVR_TASK(report);
// [uart_sleep]

// [uart_rs485]
typedef uart::Uart<uart::Config{
  .tx_buffer = 32,
  .tx_active_task = [](bool on) { PIN_D2::PORT = on; }  // DE and /RE
}> Rs485;
// [uart_rs485]

// [uart_source]
uint8_t frame[100];
uint8_t position = sizeof(frame);

typedef uart::Uart<uart::Config{
  .tx_source = []() -> std::optional<uint8_t> {
    if (position == sizeof(frame)) return {};
    return frame[position++];
  }
}> Sender;

void send_frame() {
  position = 0;
  Sender::start_sending();
}
// [uart_source]

void print_examples() {
  const uint16_t mv = 4870;
  // [uart_print]
  Serial::print("Voltage: "_flash, mv, " mV, 0x"_flash, text::Hex(mv), '\n');
  // [uart_print]
}

int main() {
  PIN_C1::DDR = ports::DataDirection::Output;
  Adc::init();
  Serial::init();
  for (;;) ALIBVR_EXEC_TASKS();
}
ALIBVR_IRQS();
