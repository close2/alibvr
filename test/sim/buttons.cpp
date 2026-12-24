#include "buttons.h"
#include "check.h"

using namespace alibvr;
using namespace alibvr::buttons;

uint8_t presses, releases, clicks, longs;
typedef Button<PIN_D2, {
  .on_press = [] { presses++; },
  .on_release = [] { releases++; },
  .on_click = [] { clicks++; },
  .on_long_press = [] { longs++; },
  .long_press_ms = 200,
  .repeat_ms = 100
}> A;
uint8_t single;
typedef Button<PIN_B0, {.connection = Connection::ToVcc, .on_long_press = [] { single++; },
                              .long_press_ms = 1500}> B;

uint8_t slow_clicks, slow_longs;
typedef Button<PIN_B1, {
  .on_click = [] { slow_clicks++; },
  .on_long_press = [] { slow_longs++; },
  .debounce_ms = 40,
  .long_press_ms = 1000,
  .repeat_ms = 500
}> Slow;

uint8_t last_row, last_column, last_pressed, matrix_events;
typedef Matrix<{.on_change = [](uint8_t r, uint8_t c, bool p) {
  last_row = r; last_column = c; last_pressed = p; matrix_events++;
}}, Rows<PIN_C0, PIN_C1>, Columns<PIN_D6, PIN_D5, PIN_D7>> Keys;

ALIBVR_BUTTONS(A, B, Slow, Keys);

void run(uint16_t ms) {
  const uint32_t start = clock::Clock;
  const uint32_t units = uint32_t(ms) * (F_CPU / 64) / 1000;
  while (uint32_t(clock::Clock) - start < units) ALIBVR_EXEC_TASKS();
}

int main() {
  check::begin();
  A::init();
  B::init();
  Slow::init();
  Keys::init();
  puts("PIN B0 0");
  run(50);
  check::equal("nothing pressed", A::is_pressed() || B::is_pressed(), false);

  // Bouncing
  for (uint8_t i = 0; i < 10; i++) {
    puts("PIN D2 0");
    run(7);
    puts("PIN D2 1");
    run(7);
  }
  check::equal("bouncing is ignored", presses, 0);

  puts("PIN D2 0");
  run(12);
  check::equal("not yet", presses, 0);
  run(18);
  check::equal("pressed", presses == 1 && A::is_pressed() && clicks == 0, true);
  puts("PIN D2 1");
  run(30);
  check::equal("released", releases == 1 && !A::is_pressed(), true);
  check::equal("click", clicks == 1 && longs == 0, true);

  puts("PIN D2 0");
  run(170);
  check::equal("not yet long", longs, 0);
  run(80);
  check::equal("long", longs, 1);
  run(200);
  check::equal("repeated", longs, 3);
  puts("PIN D2 1");
  run(30);
  check::equal("no click after a long press", presses == 2 && releases == 2 && clicks == 1, true);

  puts("PIN B0 1");
  run(1400);
  check::equal("vcc: pressed", B::is_pressed() && single == 0, true);
  run(1000);
  check::equal("vcc: long press without repeat", single, 1);

  // The clock (16 bits) wraps around in the meantime.
  puts("PIN B1 0");
  run(34);
  check::equal("debounce_ms: not yet", Slow::is_pressed(), false);
  run(20);
  check::equal("debounce_ms", Slow::is_pressed(), true);
  run(2750);
  check::equal("long times: 1, 1.5, 2 and 2.5 s", slow_longs, 4);
  puts("PIN B1 1");
  run(60);
  check::equal("long times: no click", slow_clicks == 0 && !Slow::is_pressed(), true);

  check::equal("no key", matrix_events, 0);
  puts("KEY C1 D7");
  run(50);
  check::equal("key pressed", matrix_events == 1 && last_row == 1 && last_column == 2 && last_pressed, true);
  check::equal("is_pressed", Keys::is_pressed(1, 2) && !Keys::is_pressed(0, 2) && !Keys::is_pressed(1, 0), true);
  puts("KEY OFF");
  run(50);
  check::equal("key released", matrix_events == 2 && last_row == 1 && last_column == 2 && !last_pressed, true);
  check::equal("not pressed any longer", Keys::is_pressed(1, 2), false);
  check::end();
}
ALIBVR_IRQS();
