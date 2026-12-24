#include "check.h"
#include "buffer.h"

using namespace alibvr;

struct Id;
typedef Static_Buffer<7, Id> Shared;
struct Id2;
typedef Static_Buffer<7, Id2, {.markers = true}> Reverse;

static_assert(sizeof(Buffer<8>) == 11, "no memory for unused markers");

uint8_t sent;
volatile uint16_t errors, received;
ISR(TIMER1_COMPA_vect) {
  // consumer of Shared
  static uint8_t expected = 0;
  if (!Shared::is_empty()) {
    if (Shared::pop() != expected++) errors = errors + 1;
    received = received + 1;
  }
  // producer for Reverse
  if (Reverse::push(sent, sent & 1)) sent++;
  OCR1A = TCNT1 + 150 + (sent * 7 & 0x3F);  // vary the interrupted instruction
}

int main() {
  check::begin();
  {
    Buffer<8> b;
    check::equal("empty: length", b.length(), 0);
    check::equal("empty: is_empty", b.is_empty(), true);
    for (uint8_t i = 0; i < 8; i++) b.push(i);
    check::equal("full: length", b.length(), 8);
    check::equal("full: is_full", b.is_full(), true);
    check::equal("full: push fails", b.push(99), false);
    check::equal("first in, first out", b.pop(), 0);
    b.push(8);
    for (uint8_t i = 1; i < 8; i++) b.pop();
    check::equal("wrapped", b.pop(), 8);
    check::equal("empty again", b.length(), 0);
  }
  {
    Buffer<4, {.markers = true, .overwrite_if_full = true}> b;
    for (uint8_t i = 0; i < 10; i++) b.push(i, i == 7);
    check::equal("overwrite: length", b.length(), 4);
    bool marked;
    check::equal("overwrite: oldest", b.pop(marked), 6);
    check::equal("overwrite: no marker", marked, false);
    check::equal("overwrite: next", b.pop(marked), 7);
    check::equal("overwrite: marker", marked, true);
  }
  {
    // push / pop in main, while an irq handler does the opposite.
    TCCR1B = _BV(CS10); TIMSK1 = _BV(OCIE1A); OCR1A = 1000;
    uint8_t next = 0, expected = 0;
    uint16_t main_errors = 0;
    sei();
    while (received < 20000) {
      if (Shared::push(next)) next++;
      if (!Reverse::is_empty()) {
        bool marked;
        const uint8_t v = Reverse::pop(marked);
        if (v != expected || marked != (v & 1)) main_errors++;
        expected++;
      }
    }
    cli();
    check::equal("main -> irq: errors", errors, 0);
    check::equal("irq -> main: errors", main_errors, 0);
  }
  check::end();
}
