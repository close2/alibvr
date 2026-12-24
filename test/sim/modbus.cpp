#include "check.h"
#include "modbus.h"
#include <string.h>

using namespace alibvr;
using namespace alibvr::modbus;

uint16_t values[4] = {0x0102, 0x0304, 0x0506, 0x0708};
int16_t negative = -2;
uint16_t first;
uint16_t written;
uint8_t writes;
bool lamp;
bool switches[10] = {true, false, true, true, false, false, false, false, false, true};

bool set_written(uint16_t value) {
  if (value > 1000) return false;
  written = value;
  return true;
}

template <Protocol protocol, uint16_t baud, uint16_t buffer = 256>
using S = Slave<
  {.address = 7, .protocol = protocol, .baud = baud, .max_baud_error = 1000,
         .tx_active_task = [](bool on) { PIN_D2::PORT = on; writes += on; }, .buffer = buffer},
  Register<0x100, &values>,
  Register<0xFFFF, &negative>,
  Register<0, &first>,  // must not follow 0xFFFF
  Register<0x200, [] { return written; }, set_written>,
  InputRegister<0x100, [] { return 42; }>,
  Coil<2, &lamp>,
  Coil<3, [] { return !lamp; }>,
  DiscreteInput<0, &switches>
>;
constexpr uint16_t baud = F_CPU / 16 / 52;  // 9600 with 8 MHz
typedef S<Protocol::Rtu, baud> Rtu;
typedef S<Protocol::Ascii, baud> Ascii;
typedef S<Protocol::Rtu, baud, 16> Small;

bool use_ascii = false;
// Only one Slave is possible in a normal program, which is why this is
// done without ALIBVR_MODBUS.
void on_irq(irqs::Irq irq) { use_ascii ? Ascii::Uart::handle(irq) : Rtu::Uart::handle(irq); }
_ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, Rtu::Uart::irqs, on_irq);

uint8_t message[64];
uint16_t reply_length;

template <typename Slave = Rtu>
void send(auto... bytes) {
  uint8_t i = 0;
  ((message[i++] = bytes), ...);
  reply_length = Slave::_respond(message, i);
}

void replied(const char* name, auto... bytes) {
  const uint8_t expected[] = {uint8_t(bytes)...};
  const bool ok = reply_length == sizeof(expected) && memcmp(message, expected, sizeof(expected)) == 0;
  check::equal(name, ok, true);
  if (!ok) {
    for (uint8_t i = 0; i < reply_length; i++) printf("%02X ", message[i]);
    puts("");
  }
}

void wait(uint8_t characters) {
  const uint32_t start = clock::Clock;
  const uint32_t units = uint32_t(characters) * 11 * 16 * 52 / 64;
  while (uint32_t(clock::Clock) - start < units) use_ascii ? Ascii::poll(0) : Rtu::poll(0);
}

int main() {
  PIN_D2::DDR = ports::DataDirection::Output;
  check::begin();
  send(7, 3, 1, 0, 0, 1);
  replied("read a register", 7, 3, 2, 1, 2);
  send(7, 3, 1, 1, 0, 3);
  replied("read registers", 7, 3, 6, 3, 4, 5, 6, 7, 8);
  send(7, 3, 1, 1, 0, 4);
  replied("one register too many", 7, 0x83, 2);
  send(7, 3, 0, 0xFF, 0, 1);
  replied("before the first register", 7, 0x83, 2);
  send(7, 3, 0xFF, 0xFF, 0, 1);
  replied("last address, negative", 7, 3, 2, 0xFF, 0xFE);
  send(7, 3, 0xFF, 0xFF, 0, 2);
  replied("after the last address", 7, 0x83, 2);
  send(7, 3, 1, 0, 0, 0);
  replied("no register", 7, 0x83, 3);
  send(7, 3, 1, 0, 0, 126);
  replied("126 registers", 7, 0x83, 3);
  send(7, 3, 1, 0, 0);
  replied("short", 7, 0x83, 3);
  send(7, 4, 1, 0, 0, 1);
  replied("input register", 7, 4, 2, 0, 42);
  send(7, 4, 2, 0, 0, 1);
  replied("not an input register", 7, 0x84, 2);

  send(7, 6, 1, 1, 0xAB, 0xCD);
  replied("write a register", 7, 6, 1, 1, 0xAB, 0xCD);
  check::equal("values", values[1] == 0xABCD && values[0] == 0x0102 && values[2] == 0x0506, true);
  send(7, 6, 2, 0, 0, 99);
  replied("function", 7, 6, 2, 0, 0, 99);
  check::equal("written", written, 99);
  send(7, 6, 2, 0, 4, 0);
  replied("function rejects the value", 7, 0x86, 3);
  check::equal("not written", written, 99);
  send(7, 16, 1, 2, 0, 2, 4, 1, 1, 2, 2);
  replied("write registers", 7, 16, 1, 2, 0, 2);
  check::equal("values", values[2] == 0x0101 && values[3] == 0x0202, true);
  send(7, 16, 1, 3, 0, 2, 4, 9, 9, 9, 9);
  replied("one of them doesn't exist", 7, 0x90, 2);
  check::equal("nothing was written", values[3], 0x0202);
  send(7, 16, 1, 0, 0, 2, 4, 9, 9, 9);
  replied("wrong length", 7, 0x90, 3);
  send(7, 16, 1, 0, 0, 2, 3, 9, 9, 9);
  replied("wrong number of bytes", 7, 0x90, 3);

  send(7, 2, 0, 0, 0, 10);
  replied("read inputs", 7, 2, 2, 0b00001101, 0b10);
  send(7, 2, 0, 2, 0, 2);
  replied("read 2 inputs", 7, 2, 1, 0b11);
  send(7, 2, 0, 0, 0, 11);
  replied("too many inputs", 7, 0x82, 2);
  send(7, 5, 0, 2, 0xFF, 0);
  replied("write a coil", 7, 5, 0, 2, 0xFF, 0);
  check::equal("lamp", lamp, true);
  send(7, 1, 0, 2, 0, 2);
  replied("read coils", 7, 1, 1, 0b01);
  send(7, 5, 0, 2, 1, 0);
  replied("coil: wrong value", 7, 0x85, 3);
  send(7, 5, 0, 3, 0xFF, 0);
  replied("coil: read only", 7, 0x85, 2);
  send(7, 15, 0, 2, 0, 1, 1, 0);
  replied("write coils", 7, 15, 0, 2, 0, 1);
  check::equal("lamp", lamp, false);

  send(7, 7);
  replied("unknown function", 7, 0x87, 1);
  send(8, 6, 1, 1, 0, 1);
  check::equal("other slave", reply_length == 0 && values[1] == 0xABCD, true);
  send(0, 6, 1, 1, 0, 1);
  check::equal("broadcast", reply_length == 0 && values[1] == 1, true);
  send(0, 3, 1, 1, 0, 1);
  check::equal("broadcast: reading", reply_length, 0);
  send<Small>(7, 3, 1, 0, 0, 4);
  replied("fits into the buffer", 7, 3, 8, 1, 2, 0, 1, 1, 1, 2, 2);
  send<Small>(7, 2, 0, 0, 0, 200);
  replied("doesn't fit", 7, 0x82, 3);

  // The complete connection.  The checksums were calculated with another program.
  writes = 0;
  values[1] = 0xABCD;
  Rtu::init();
  puts("SENDX 07 03 01 01 00 01 D4 50 = 07 03 02 AB CD 8E E1");
  wait(45);
  check::equal("active for one message", writes == 1 && !PIN_D2::PORT, true);
  puts("SENDX 07 03 01 01 00 01 D4 51");
  wait(45);
  check::equal("wrong checksum", writes, 1);
  puts("SENDX 08 03 01 01 00 01 D4 AF");
  wait(45);
  check::equal("another slave", writes, 1);
  puts("SENDX 07 03 01 01 00 01 D4 50 = 07 03 02 AB CD 8E E1");
  wait(45);
  check::equal("after errors", writes, 2);
  Rtu::Uart::flush();

  // The main program is busy between two messages.  The first one isn't complete, and the clock
  // (16 bits) has the same value again when the second one starts.
  constexpr uint16_t character = 11 * 16 * 52 / 64;
  for (uint8_t i = 0; i < 5; i++) {
    const uint32_t before = clock::Clock;
    puts("SENDX 07 03                                                ");
    while (!clock::duration_passed(before, 65536ul - character + i * character));
    puts("SENDX 07 03 01 01 00 01 D4 50 = 07 03 02 AB CD 8E E1       ");
    wait(45);
  }
  check::equal("a busy main program", writes, 7);
  Rtu::Uart::flush();

  use_ascii = true;
  Ascii::init();
  // x:07:070301010001F3 without the end of the line
  puts("SENDX 78 3A 30 37 3A 30 37 30 33 30 31 30 31 30 30 30 31 46 33 0D");
  wait(45);
  check::equal("ascii: not complete", writes, 7);
  // :070302ABCD7C
  puts("SENDX 0A = 3A 30 37 30 33 30 32 41 42 43 44 37 43 0D 0A");
  wait(45);
  check::equal("ascii: complete", writes, 8);
  puts("SENDX 3A 30 37 30 33 30 31 30 31 30 30 30 31 46 34 0D 0A");
  wait(45);
  check::equal("ascii: wrong checksum", writes, 8);
  puts("SENDX 3A 30 37 30 33 30 31 30 31 30 30 30 31 46 0D 0A");
  wait(45);
  check::equal("ascii: half a byte", writes, 8);
  Ascii::turn_off();
  const bool is_off = UCSR0B == 0 && !PIN_D2::PORT;
  PRR = 0;
  check::begin();
  check::equal("turned off", is_off, true);
  check::end();
}
ALIBVR_IRQS();
