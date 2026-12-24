#include "check.h"
#include "spi.h"

using namespace alibvr;
using namespace alibvr::spi;

static_assert(_clock(F_CPU).divisor == 2 && _clock(F_CPU / 2).divisor == 2 && _clock(F_CPU / 2 - 1).divisor == 4);
static_assert(_clock(F_CPU / 128 + 1).divisor == 128 && _clock(F_CPU / 128 - 1).divisor == 0);
static_assert(Device<PIN_C0, Config{.max_frequency = F_CPU / 10}>::frequency == F_CPU / 16);

typedef Device<PIN_C0> A;
typedef Device<PIN_D7, Config{.max_frequency = F_CPU / 8, .mode = 3, .lsb_first = true}> B;

typedef Slave<SlaveConfig{.on_byte = [](uint8_t c) -> uint8_t { return c + 1; }}> Echo;
typedef Slave<SlaveConfig{.mode = 2, .tx_buffer = 4, .rx_buffer = 4, .idle = 0xEE}> Buffered;
bool use_buffered = false;
// Only one of them may be used in a real program.
void on_irq(irqs::Irq irq) { use_buffered ? Buffered::handle(irq) : Echo::handle(irq); }
ALIBVR_IRQ_TASK(SPI_STC, on_irq);

void wait() { for (uint32_t i = 0; i < F_CPU / 400; i++) asm volatile(""); }

int main() {
  check::begin();
  A::init();
  B::init();
  check::equal("not selected", bool(PIN_C0::PIN) && bool(PIN_D7::PIN), true);
  check::equal("outputs", DDRB & 0b111111, 0b101100);
  {
    const auto a = A::select();
    check::equal("selected", bool(PIN_C0::PIN), false);
    check::equal("SPCR", SPCR & 0b11111100, _BV(SPE) | _BV(MSTR));
    a.transfer(0x10);
    check::equal("transfer", a.transfer(0x20), 0x11);
    const uint8_t bytes[] = {1, 2, 3};
    a.write(bytes);
    uint8_t received[2];
    a.read(received);
    check::equal("read", received[0] == 4 && received[1] == 0, true);
  }
  check::equal("deselected", bool(PIN_C0::PIN), true);
  {
    const auto b = B::select();
    check::equal("mode 3", SPCR, _BV(SPE) | _BV(MSTR) | _BV(DORD) | _BV(CPOL) | _BV(CPHA) | _BV(SPR0));
    check::equal("double speed", SPSR & 1, 1);
    check::equal("other device", !PIN_D7::PIN && PIN_C0::PIN, true);
  }

  Echo::init();
  check::equal("SPCR slave", SPCR, _BV(SPE) | _BV(SPIE));
  puts("SPI 01 02 AA = FF 02 03");
  wait();
  Echo::turn_off();

  use_buffered = true;
  Buffered::init();
  check::equal("SPCR slave mode 2", SPCR, _BV(SPE) | _BV(SPIE) | _BV(CPOL));
  Buffered::write(5);
  Buffered::write(6);
  puts("SPI 11 12 13 14 15 = EE 05 06 EE EE");
  wait();
  uint8_t ok = 0;
  for (uint8_t c = 0x11; c <= 0x14; c++) ok += Buffered::read() == c;
  check::equal("buffered", ok, 4);
  check::equal("byte 5 was lost", Buffered::read().has_value(), false);
  check::end();
}
ALIBVR_IRQS();
