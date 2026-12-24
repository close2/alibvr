#include "check.h"
#include "timers.h"

using namespace alibvr::timers;

// The values are taken from the tables in the datasheet.
#if F_CPU == 8000000
// frequency chooses the smallest possible prescale
typedef Timer<1, {.mode = Mode::FastPwm, .frequency = 50}> Servo;
static_assert(Servo::prescale == ClockSelect::Clock8 && Servo::top == 19999);
static_assert(Servo::us_to_ticks<1500>() == 1500);
typedef Timer<2, {.mode = Mode::Ctc, .frequency = 1000}> Khz;
static_assert(Khz::prescale == ClockSelect::Clock32 && Khz::top == 249);
typedef Timer<1, {.mode = Mode::PhaseCorrectPwm, .frequency = 1000}> Motor;
static_assert(Motor::prescale == ClockSelect::Clock1 && Motor::top == 4000);
// Counts up and down: the output is on in both directions
static_assert(Motor::us_to_ticks<500>() == 2000);
typedef Timer<1, {.mode = Mode::PhaseAndFrequencyCorrectPwm, .frequency = 50}> SlowServo;
static_assert(SlowServo::top == 10000 && SlowServo::us_to_ticks<1500>() == 750);
typedef Timer<1, {.mode = Mode::Ctc, .frequency = 1}> Slow;
static_assert(Slow::prescale == ClockSelect::Clock256 && Slow::top == 31249);
#endif
static_assert(Timer<2, {.mode = Mode::FastPwm}>::top == 255);
static_assert(Timer<1, {.mode = Mode::Normal}>::top == 65535);

volatile uint16_t runs_a, runs_b, runs_overflow;
void a() { runs_a = runs_a + 1; }
void b() { runs_b = runs_b + 1; }

typedef Timer<2, {.mode = Mode::Ctc, .frequency = 4000, .task_a = a, .task_b = b}> Ticker;
ALIBVR_TIMER(Ticker);
typedef Timer<1, {
  .mode = Mode::FastPwm, .prescale = ClockSelect::Clock8, .top = 0x1FF,
  .task_overflow = [] { runs_overflow = runs_overflow + 1; }}> Overflow;
ALIBVR_TIMER(Overflow);

template <typename T>
void check_1(const char* name, uint8_t a, uint8_t b) {
  T::init();
  if (TCCR1A != a || TCCR1B != b) {
    printf("FAIL %s: TCCR1A %x TCCR1B %x, expected %x %x\n", name, TCCR1A, TCCR1B, a, b);
  } else {
    printf("ok   %s\n", name);
  }
}
template <typename T>
void check_2(const char* name, uint8_t a, uint8_t b) {
  T::init();
  if (TCCR2A != a || TCCR2B != b) {
    printf("FAIL %s: TCCR2A %x TCCR2B %x, expected %x %x\n", name, TCCR2A, TCCR2B, a, b);
  } else {
    printf("ok   %s\n", name);
  }
}

int main() {
  check::begin();
  using enum Mode;
  using enum Output;
  using enum ClockSelect;

  // The bits:  COM1A COM1B 00 WGM1:0,  000 WGM3:2 CS
  check_1<Timer<1, {.mode = Normal, .prescale = Clock1024}>>("1: normal", 0, 0b00'101);
  check_1<Timer<1, {.mode = Ctc, .prescale = Clock1, .output_a = Toggle}>>(
    "1: ctc, toggle", 0b01'00'00'00, 0b01'001);
  check_1<Timer<1, {.mode = FastPwm, .top = 0xFF, .output_a = NonInverting}>>(
    "1: fast pwm 8 bit", 0b10'00'00'01, 0b01'011);
  check_1<Timer<1, {.mode = FastPwm, .top = 0x1FF, .output_b = Inverting}>>(
    "1: fast pwm 9 bit", 0b00'11'00'10, 0b01'011);
  check_1<Timer<1, {.mode = FastPwm, .top = 0x3FF}>>("1: fast pwm 10 bit", 0b11, 0b01'011);
  check_1<Timer<1, {.mode = FastPwm, .top = 1000, .output_a = NonInverting, .output_b = NonInverting}>>(
    "1: fast pwm with ICR1", 0b10'10'00'10, 0b11'011);
  check::equal("1: ICR1", ICR1, 1000);
  check_1<Timer<1, {.mode = PhaseCorrectPwm, .top = 0x3FF}>>("1: phase correct 10 bit", 0b11, 0b00'011);
  check_1<Timer<1, {.mode = PhaseCorrectPwm, .top = 2000}>>("1: phase correct with ICR1", 0b10, 0b10'011);
  check_1<Timer<1, {.mode = PhaseAndFrequencyCorrectPwm, .top = 0xFF}>>(
    "1: phase and frequency correct", 0b00, 0b10'011);
  check_1<Timer<1, {.prescale = ClockTRising}>>("1: external clock", 0, 0b111);

  check_2<Timer<2, {.mode = FastPwm, .prescale = Clock32, .output_a = NonInverting}>>(
    "2: fast pwm", 0b10'00'00'11, 0b0'011);
  check::equal("2: pin is an output", bool(DDRB & _BV(3)), true);
  check_2<Timer<2, {.mode = FastPwm, .prescale = Clock1024, .top = 99, .output_b = NonInverting}>>(
    "2: fast pwm with OCR2A", 0b00'10'00'11, 0b1'111);
  check::equal("2: OCR2A", OCR2A, 99);
  check_2<Timer<2, {.mode = PhaseCorrectPwm, .prescale = Clock1}>>("2: phase correct", 0b01, 0b001);
  check_2<Timer<2, {.mode = PhaseCorrectPwm, .prescale = Clock8, .top = 99}>>(
    "2: phase correct with OCR2A", 0b01, 0b1'010);

  typedef Timer<0, {.mode = FastPwm, .output_a = NonInverting, .output_b = Inverting}> Pwm0;
  Pwm0::init();
  check::equal("0: TCCR0A", TCCR0A, 0b10'11'00'11);
  check::equal("0: TCCR0B", TCCR0B, 0b011);
  Pwm0::A::disconnect();
  check::equal("0: disconnect", TCCR0A, 0b00'11'00'11);
  Pwm0::A::connect();
  check::equal("0: connect", TCCR0A, 0b10'11'00'11);
  Pwm0::B::set(77);
  check::equal("0: set", OCR0B, 77);

  // Tasks.  Timer1 without irqs measures 100 ms.
  cli();
  Ticker::B::set(3);
  Ticker::init();
  typedef Timer<1, {.prescale = Clock256}> Measure;
  Measure::init();
  sei();
  while (Measure::counter() < F_CPU / 2560);
  cli();
  const uint16_t runs = runs_a;
  if (runs < 399 || runs > 401) printf("FAIL 4 kHz: %u\n", runs);
  check::equal("task_b", uint16_t(runs_b - runs + 1) <= 2, true);

  typedef Timer<1, {.mode = Ctc, .prescale = Clock1024, .top = 60000}> SlowTimer;
  SlowTimer::init();
  SlowTimer::set_counter(50000);
  check::equal("set_counter", SlowTimer::counter() - 50000 < 5, true);
  SlowTimer::set_top(100);
  check::equal("set_top doesn't miss the match", SlowTimer::counter() <= 100, true);

  Ticker::stop();
  const uint8_t stopped = Ticker::counter();
  for (uint16_t i = 0; i < 1000; i++) asm volatile("");
  check::equal("stop", Ticker::counter(), stopped);

  runs_overflow = 0;
  Overflow::init();
  while (runs_overflow < 5);
  check::equal("task_overflow", Overflow::counter() < 100, true);
  Overflow::stop();
  check::end();
}
ALIBVR_IRQS();
