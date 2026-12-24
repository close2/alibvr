#include "check.h"
#include "stepper.h"

using namespace alibvr;
using namespace alibvr::stepper;

constexpr uint32_t ticks = F_CPU / 800;      // 1250, 10000 or 20000
constexpr uint32_t tick_us = 1000000 / ticks;
constexpr uint16_t speed = ticks / 10;       // 125, 1000 or 2000
constexpr uint32_t acceleration = speed * 4ul;

typedef StepDirection<{.step = PIN_D4(), .direction = PIN_D5(), .enable = PIN_D6(),
                       .max_speed = speed, .acceleration = acceleration}> A;
typedef StepDirection<{.step = PIN_B1(), .direction = PIN_B0(), .enable = PIN_D7(), .reverse = true,
                       .max_speed = ticks / 2, .acceleration = ticks * 5,
                       .release_after_ms = 100, .pulse_us = 4}> B;
typedef FourWires<{.in1 = PIN_C0(), .in2 = PIN_C1(), .in3 = PIN_B2(), .in4 = PIN_D2(),
                   .max_speed = speed / 2, .acceleration = speed, .release_after_ms = 50}> C;
typedef FourWires<{.in1 = PIN_C2(), .in2 = PIN_C3(), .in3 = PIN_C4(), .in4 = PIN_C5(),
                   .half_steps = false, .reverse = true, .max_speed = 20,
                   .acceleration = 40}> D;  // slow
typedef Motors<{}, A, B, C, D> All;
ALIBVR_STEPPER(All);

static_assert(All::tick_frequency == ticks);
static_assert(Motors<{.timer = 1, .tick_frequency = 5000}, A>::irqs == irqs::Irq::IRQ_TIMER1_COMPA);

// 0x10000 is one step per tick.  The acceleration is never higher than wanted.
consteval bool precise(uint32_t frequency, uint16_t max_speed, uint32_t acceleration) {
  const _Ramp r = _ramp(frequency, max_speed, acceleration);
  const double s = double(r.max) * frequency / 65536;
  const double a = double(r.change) * frequency / 65536 * frequency / r.period;
  return s <= max_speed && s > max_speed * 0.985 && a > acceleration * 0.95 && a <= acceleration * 1.0001;
}
static_assert(precise(10000, 500, 1000) && precise(10000, 5000, 1000) && precise(10000, 1000, 10000));
static_assert(precise(20000, 10000, 20000) && precise(1250, 100, 100) && precise(10000, 1000, 50));
static_assert(_ramp(10000, 20, 10).can_stop && _ramp(20000, 20, 20).can_stop && _ramp(1250, 5, 5).can_stop);
static_assert(_ramp(10000, 1000, 1).change == 0 || !_ramp(10000, 1000, 1).can_stop);  // 500000 steps
static_assert(_ramp(10000, 5000, 5000000).change == 0 && _ramp(10000, 100, 5000000).change != 0);

void wait_ms(uint16_t ms) { while (ms--) __builtin_avr_delay_cycles(F_CPU / 1000); }

template <typename M>
bool wait() {  // at most 20 s
  for (uint16_t i = 0; M::is_moving(); i++) {
    if (i == 20000) return false;
    wait_ms(1);
  }
  return true;
}
template <typename M>
void ramp(uint8_t number, uint32_t max_speed, uint32_t a) {
  printf("RAMP %u %lu %lu %lu\n", number, max_speed, a, tick_us);
}

int main() {
  check::begin();
  puts("STEPPER 0 D4 D5 D6 1.9 0.65");
  puts("STEPPER 1 B1 B0 D7 1.9 0.65");
  puts("COILS 2 C0 C1 B2 D2 1");
  puts("COILS 3 C2 C3 C4 C5 2");
  puts("MAX_CYCLES 7 0");
  All::init();
  wait_ms(1);
  puts("POWER 0 1");
  puts("POWER 1 0");  // released
  puts("POWER 2 0");
  puts("POWER 3 1");
  check::equal("doesn't move", All::is_moving() || A::position() != 0, false);

  // Trapezoid: the maximum speed is reached
  A::move_to(speed);
  check::equal("moves", A::is_moving() && All::is_moving() && !B::is_moving(), true);
  check::equal("stops", wait<A>(), true);
  check::equal("position", A::position(), speed);
  printf("POSITION 0 %u\n", speed);
  ramp<A>(0, speed, acceleration);

  // Triangle: it isn't reached.  Backwards.
  puts("LOG 0");
  A::move_by(-int32_t(speed / 8));
  wait<A>();
  printf("POSITION 0 %u\n", speed - speed / 8);
  ramp<A>(0, speed, acceleration);

  // Short distances
  A::set_position(0);
  bool ok = true;
  for (int8_t distance = -5; distance <= 5; distance++) {
    A::move_to(distance);
    ok = ok && wait<A>() && A::position() == distance;
  }
  check::equal("short distances", ok, true);
  printf("POSITION 0 %u\n", speed - speed / 8 + 5);
  check::equal("still has power", PIN_D6::PORT, false);

  // Reversal while moving fast.  The model reports wrong signals.
  A::set_position(0);
  A::move_to(30000);
  wait_ms(400);
  const int32_t turn = A::position();
  puts("LOG 0");
  A::move_to(-10);
  wait<A>();
  check::equal("reversal", turn > int32_t(50 / (8000000 / F_CPU + 1)) && A::position() == -10, true);
  printf("POSITION 0 %d\n", speed - speed / 8 + 5 - 10);

  // A closer target, which can't be reached without reversal
  A::move_to(30000);
  wait_ms(400);
  const int32_t closer = A::position() + 2;
  A::move_to(closer);
  wait_ms(30);
  check::equal("overshoot", A::position() > closer - 2, true);
  wait<A>();
  check::equal("and back", A::position() == closer, true);
  // A target which is farther away, while the motor already becomes slower
  A::set_position(0);
  A::move_to(speed / 4);
  wait_ms(400);
  A::move_to(speed / 2);
  wait<A>();
  check::equal("farther away", A::position(), speed / 2);

  // stop
  A::set_position(0);
  A::move_to(-30000);
  wait_ms(500);
  const int32_t before = A::position();
  puts("LOG 0");
  A::stop();
  check::equal("stop: isn't immediately", A::is_moving(), true);
  wait<A>();
  const int32_t steps = before - A::position();
  const uint32_t expected = uint32_t(speed) * speed / 2 / acceleration;
  check::equal("stop: distance", steps > int32_t(expected * 9 / 10 - 2) && steps < int32_t(expected * 11 / 10 + 20), true);
  const int32_t stopped = A::position();
  wait_ms(50);
  check::equal("stop: doesn't move", A::position() == stopped && !A::is_moving(), true);
  A::move_by(3);
  wait<A>();
  check::equal("move_by after stop", A::position() == stopped + 3, true);
  A::move_by(1000);
  wait_ms(200);
  A::emergency_stop();
  const int32_t emergency = A::position();
  wait_ms(20);
  check::equal("emergency stop", A::position() == emergency && !A::is_moving(), true);
  A::set_enabled(false);
  puts("POWER 0 0");
  A::set_enabled(true);
  puts("POWER 0 1");

  // Coils
  A::set_position(0);
  C::move_to(101);
  D::move_to(-50);
  wait<C>();
  puts("POSITION 2 101");
  ramp<C>(2, speed / 2, speed);
  puts("POWER 2 1");
  wait_ms(80);
  puts("POWER 2 0");
  C::set_position(1000);  // must not change the coils
  C::move_to(960);
  wait<C>();
  puts("POSITION 2 61");
  check::equal("C", C::position(), 960);
  wait<D>();
  puts("POSITION 3 50");  // reverse
  ramp<D>(3, 20, 40);
  puts("POWER 3 1");
  check::equal("D", D::position() == -50, true);

  // All of them at the same time.  B with the highest possible speed.
  puts("LOG 0");
  puts("LOG 1");
  A::move_to(speed);
  B::move_to(-int32_t(ticks));
  C::move_to(0);
  D::move_to(50);
  check::equal("all", wait<All>(), true);
  check::equal("positions", A::position() == speed && B::position() == -int32_t(ticks) && C::position() == 0 && D::position() == 50, true);
  printf("POSITION 1 %u\n", uint16_t(ticks));  // reverse
  ramp<A>(0, speed, acceleration);
  ramp<B>(1, ticks / 2, ticks * 5);
  B::move_by(3);
  wait<B>();
  puts("POWER 1 1");
  wait_ms(150);
  puts("POWER 1 0");

  A::move_by(1000);
  wait_ms(200);
  check::equal("moves again", A::is_moving(), true);
  All::turn_off();
  const int32_t off = A::position();
  wait_ms(20);
  check::equal("turn off", A::position() == off && !All::is_moving(), true);
  puts("POWER 0 0");
  puts("POWER 2 0");
  All::init();
  A::move_by(3);
  check::equal("turned on again", wait<A>() && A::position() == off + 3, true);
  puts("MAX_CYCLES 7 1300");
  check::end();
}
ALIBVR_IRQS();
