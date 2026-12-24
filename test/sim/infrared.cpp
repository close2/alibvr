#include "check.h"
#include "infrared.h"

using namespace alibvr;
using namespace alibvr::infrared;

typedef Receiver<PIN_D4> Remote;
ALIBVR_INFRARED(Remote);

// The same pin
volatile uint8_t tasks, repeats;
typedef Receiver<PIN_D4, {.task = [](Code c) { tasks = tasks + 1; repeats = repeats + c.is_repeat; }}> WithTask;
ALIBVR_INFRARED(WithTask);

typedef Sender<> Led;

consteval std::optional<Code> decode(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
  const uint8_t bytes[] = {a, b, c, d};
  return _decode(bytes);
}
static_assert(decode(0x12, 0xED, 0x34, 0xCB) == Code{0x12, 0x34, false});
static_assert(decode(0x12, 0xEC, 0x34, 0xCB) == Code{0xEC12, 0x34, false});
static_assert(!decode(0x12, 0xED, 0x34, 0xCA));
static_assert(_units<9000>() == (F_CPU / 1000 * 9 + 32) / 64);

void wait_ms(uint16_t ms) { while (ms--) __builtin_avr_delay_cycles(F_CPU / 1000); }

// Prints the command, and returns address, command (and 0x1000000 if it is a repeat).
constexpr uint32_t nothing = 0xFFFFFFFF;
uint32_t after(const char* command, uint16_t ms = 85) {
  puts(command);
  wait_ms(ms);
  const auto code = Remote::read();
  if (!code) return nothing;
  return uint32_t(code->is_repeat) << 24 | uint32_t(code->address) << 8 | code->command;
}
constexpr uint32_t repeat = 0x1000000;

int main() {
  check::begin();
  puts("IR_MODULE D4");
  Remote::init();
  WithTask::init();
  wait_ms(1);
  check::equal("nothing", Remote::read().has_value(), false);
  check::equal("a repeat without code", after("IR_REPEAT 100 0"), nothing);
  check::equal("code", after("IR_SEND 00 FF 30 CF = 100 0"), 0x0030);
  check::equal("only once", Remote::read().has_value(), false);
  check::equal("repeat", after("IR_REPEAT 100 0"), repeat | 0x0030);
  check::equal("next repeat", after("IR_REPEAT 100 0"), repeat | 0x0030);
  check::equal("all bits", after("IR_SEND A5 5A 81 7E = 100 0"), 0xA581);
  check::equal("extended address", after("IR_SEND 34 12 FF 00 = 100 0"), 0x1234FF);
  wait_ms(300);
  check::equal("too late", after("IR_REPEAT 100 0"), nothing);

  // Tolerance: remote controls without a crystal, and modules which change the length
  check::equal("20% slower", after("IR_SEND 01 FE 02 FD = 119 0", 100), 0x0102);
  check::equal("20% slower: repeat", after("IR_REPEAT 119 0"), repeat | 0x0102);
  check::equal("20% faster", after("IR_SEND 01 FE 03 FC = 81 0"), 0x0103);
  check::equal("20% faster: repeat", after("IR_REPEAT 81 0"), repeat | 0x0103);
  check::equal("longer pulses", after("IR_SEND 01 FE 04 FB = 100 200"), 0x0104);
  check::equal("longer pulses: repeat", after("IR_REPEAT 100 200"), repeat | 0x0104);
  check::equal("shorter pulses", after("IR_SEND 01 FE 05 FA = 100 -200"), 0x0105);
  check::equal("shorter pulses: repeat", after("IR_REPEAT 100 -200"), repeat | 0x0105);
  check::equal("both", after("IR_SEND 01 FE 06 F9 = 90 150"), 0x0106);

  // Errors
  check::equal("wrong checksum", after("IR_SEND 00 FF 30 CE = 100 0"), nothing);
  check::equal("no repeat after an error", after("IR_REPEAT 100 0"), nothing);
  check::equal("aborted", after("IR_ABORT 00 FF 30 CF = 20"), nothing);
  check::equal("code after an aborted one", after("IR_SEND 00 FF 31 CE = 100 0"), 0x0031);
  check::equal("aborted after the last bit", after("IR_ABORT 00 FF 30 CF = 31"), nothing);
  check::equal("only the start", after("IR_RAW 9000"), nothing);
  check::equal("another protocol", after("IR_RAW 2400 600 1200 600 600 600 1200 600 600 600 1200 600 600"), nothing);
  check::equal("noise", after("IR_RAW 50 300 9000 30 4400 20 60 4500 560 560 10 1000 560 1690 9000 9000 560"), nothing);
  check::equal("code after noise", after("IR_SEND 00 FF 32 CD = 100 0"), 0x0032);
  puts("IR_RAW 9000 4500 560 1690 560 5000 560 560 9000 2250 560");  // aborted, then a repeat
  wait_ms(50);
  const auto code = Remote::read();
  check::equal("repeat after an aborted code", code && code->is_repeat && code->command == 0x32, true);

  // The first code isn't overwritten by its repeats, only by another one.
  tasks = 0;
  repeats = 0;
  puts("IR_SEND 00 FF 40 BF = 100 0");
  wait_ms(85);
  check::equal("repeat before read()", after("IR_REPEAT 100 0"), 0x0040);
  puts("IR_SEND 00 FF 41 BE = 100 0");
  wait_ms(85);
  check::equal("new code before read()", after("IR_SEND 00 FF 42 BD = 100 0"), 0x0042);
  check::equal("task", tasks == 4 && repeats == 1, true);
  Remote::turn_off();
  WithTask::turn_off();
  check::equal("turned off", after("IR_SEND 00 FF 43 BC = 100 0"), nothing);

  // Sender
  puts("IR_LED D3");
  Led::init();
  wait_ms(2);
  Led::send(0x00, 0x30);
  puts("IR_EXPECT 00 FF 30 CF");
  Led::send_repeat();
  puts("IR_EXPECT REPEAT");
  puts("IR_GAP 110");
  Led::send_repeat();
  puts("IR_EXPECT REPEAT");
  puts("IR_GAP 110");
  Led::send(0x12A5, 0xFF);
  puts("IR_EXPECT A5 12 FF 00");
  puts("IR_GAP 110");
  wait_ms(200);
  Led::send(0xFF, 0x80);  // doesn't have to wait
  puts("IR_EXPECT FF 00 80 7F");
  check::equal("off", PIN_D3::PIN, false);
  Led::turn_off();
  check::end();
}
ALIBVR_IRQS();
