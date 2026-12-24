#include "check.h"
#include "uart.h"
#include <string.h>

// The simulator sends the rest of every line which starts with SEND.  Lines
// which start with "is" are compared with the expected text by the test itself.
using namespace alibvr;
using namespace alibvr::uart;

// Compile time results.  See the tables in the datasheet.
#if F_CPU == 8000000
static_assert(_baud_rate(9600).ubrr == 51 && !_baud_rate(9600).double_speed);
static_assert(_baud_rate(38400).ubrr == 12 && _baud_rate(38400).error == 2);
static_assert(_baud_rate(57600).ubrr == 16 && _baud_rate(57600).double_speed);
static_assert(_baud_rate(115200).error > 25);
#elif F_CPU == 16000000
static_assert(_baud_rate(115200).ubrr == 16 && _baud_rate(115200).double_speed);
#elif F_CPU == 1000000
static_assert(_baud_rate(9600).ubrr == 12 && _baud_rate(9600).double_speed);
#endif

constexpr uint32_t baud = F_CPU / 16 / 26;  // 38400 with 16 MHz
constexpr uint16_t any_error = 1000;

template <typename> void template_task(uint8_t) {}
static_assert(Uart<{.rx_task = template_task<int>, .max_baud_error = any_error}>::needs_irq);

volatile uint8_t task_bytes, task_sum, buffer_full;
void on_byte(uint8_t c) { task_bytes = task_bytes + 1; task_sum = task_sum + c; }
void on_error(Error e) { if (e == Error::BufferFull) buffer_full = buffer_full + 1; }

typedef Uart<Config{.baud = baud, .max_baud_error = any_error}> Polling;  // with the name of the struct
typedef Uart<{.baud = baud, .tx_buffer = 10, .rx_buffer = 8, .rx_task = on_byte,
                    .error_task = on_error, .max_baud_error = any_error}> Buffered;
ALIBVR_UART(Buffered);

// Text is written into a string to compare it
char text_buffer[40];
uint8_t text_length;
void put(char c) { text_buffer[text_length++] = c; text_buffer[text_length] = 0; }
#define CHECK_TEXT(expected, ...) \
  text_length = 0; \
  text::print<put>(__VA_ARGS__); \
  check::equal(expected, strcmp(text_buffer, expected), 0)

void delay_bytes(uint8_t count) {
  while (count--) for (uint16_t i = 0; i < 26 * 16 * 10 / 4; i++) asm volatile("");
}

int main() {
  // Must not wait forever if nothing has ever been sent.
  Polling::init();
  Polling::flush();

  check::begin();
  CHECK_TEXT("0", 0);
  CHECK_TEXT("255", uint8_t(255));
  CHECK_TEXT("-128", int8_t(-128));
  CHECK_TEXT("-32768", int16_t(-32768));
  CHECK_TEXT("65535", uint16_t(65535));
  CHECK_TEXT("-2147483648", int32_t(-2147483648));
  CHECK_TEXT("4294967295", uint32_t(4294967295));
  CHECK_TEXT("100", 100L);
  CHECK_TEXT("0A", text::Hex(uint8_t(10)));
  CHECK_TEXT("00FF1234", text::Hex(uint32_t(0xFF1234)));
  CHECK_TEXT("x", 'x');
  CHECK_TEXT("flash", "flash"_flash);
  while (!(UCSR0A & _BV(UDRE0)));
  delay_bytes(2);

  // Without buffers
  Polling::init();
  check::equal("nothing received", Polling::read().has_value(), false);
  Polling::print("SEND ab"_flash, '\n');
  const uint8_t a = Polling::wait_and_read();
  const uint8_t b = Polling::wait_and_read();
  check::equal("polling", a == 'a' && b == 'b', true);

  // With buffers
  Polling::flush();
  Buffered::init();
  Buffered::print("SEND 12345\n"_flash);  // longer than tx_buffer
  Buffered::flush();
  check::equal("flush waits for the last byte", bool(UCSR0A & _BV(TXC0)) && !(UCSR0B & _BV(UDRIE0)), true);
  while (task_bytes < 5);
  check::equal("rx_task", task_sum, uint8_t('1' + '2' + '3' + '4' + '5'));
  uint8_t ok = 0;
  for (char c = '1'; c <= '5'; c++) ok += Buffered::read() == uint8_t(c);
  check::equal("rx_buffer", ok, 5);
  check::equal("rx_buffer is empty", Buffered::read().has_value(), false);

  check::equal("no error", buffer_full, 0);
  Buffered::print("SEND 0123456789\n");
  while (task_bytes < 15);
  check::equal("rx_buffer is full", buffer_full, 2);
  check::equal("the oldest bytes are kept", Buffered::read() == uint8_t('0'), true);

  // Must not wait forever if irqs are disabled.
  Buffered::flush();
  cli();
  Buffered::print("ok   irqs are disabled\n");
  Buffered::flush();
  check::equal("flush with disabled irqs", bool(UCSR0A & _BV(TXC0)), true);
  sei();

  // The bits of UCSR0C
  Uart<{.baud = baud, .data_bits = 7, .parity = Parity::Even, .stop_bits = 2, .max_baud_error = any_error}>::init();
  const uint8_t even = UCSR0C;
  Uart<{.baud = baud, .parity = Parity::Odd, .max_baud_error = any_error}>::init();
  const uint8_t odd = UCSR0C;
  Polling::init();
  const uint8_t normal = UCSR0C;
  check::equal("7E2", even, 0b00'10'1'10'0);
  check::equal("8O1", odd, 0b00'11'0'11'0);
  check::equal("8N1", normal, 0b00'00'0'11'0);
  Polling::turn_off();
  check::begin();
  PRR = 0;
  UCSR0B = _BV(TXEN0);
  check::end();
}
ALIBVR_IRQS();
