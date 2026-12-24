#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

#include "irqs.h"
#include "ports.h"
#include "internal/clock_select.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Timers and pwm.
 *
 * @snippet{trimleft} example_pwm.cpp timer_ex_pwm
 *
 * All settings are in a Config, which is a template argument.  Only list
 * the settings you want to change.
 *
 * | Timer | Bits | Pin A  | Pin B  | Remarks                             |
 * | ----- | ---- | ------ | ------ | ----------------------------------- |
 * | 0     | 8    | OC0A 6 | OC0B 5 | Shared with the clock.  Only pwm.   |
 * | 1     | 16   | OC1A 9 | OC1B 10|                                     |
 * | 2     | 8    | OC2A 11| OC2B 3 |                                     |
 *
 * If the Config contains tasks, the timer must be registered with
 * `ALIBVR_TIMER(MyTimer);` and `ALIBVR_IRQS();` must be added after your
 * main.  Otherwise linking fails.
 *
 * This file doesn't start the system clock.
 **/


/**
 * @brief Timer and pwm related code is in this namespace.
 **/
namespace alibvr::timers {

  /// @brief Export of `alibvr::internal::clock_select::ClockSelect`
  typedef alibvr::internal::clock_select::ClockSelect ClockSelect;

  // [timer_modes]
  enum class Mode : uint8_t {
    /// @brief Counts from 0 to the maximum, and starts again.
    Normal,
    /// @brief "Clear timer on compare match":  counts from 0 to top.
    /// Use this to execute a task regularly.
    Ctc,
    /// @brief The output is switched on at 0 and off at the value of the unit.
    FastPwm,
    /// @brief Counts up and down.  Half the frequency of FastPwm, but pulses
    /// are symmetric.  Recommended for motors.
    PhaseCorrectPwm,
    /// @brief The same as PhaseCorrectPwm, but the frequency may be changed
    /// while the timer is running.  Only Timer1.
    PhaseAndFrequencyCorrectPwm
  };
  // [timer_modes]

  /// @brief What happens with the pin of a unit.  The values are written to
  /// the COMnx bits.
  // [timer_outputs]
  enum class Output : uint8_t {
    Disconnected = 0,
    // Normal and Ctc:
    Toggle = 1,
    ClearOnMatch = 2,
    SetOnMatch = 3,
    // Pwm:
    NonInverting = 2,  // set(max) is always on
    Inverting = 3      // set(max) is always off
  };
  // [timer_outputs]

  typedef void (*Task)();

  /**
   * @brief All settings of a timer.
   *
   * Either choose a frequency, or prescale and top.
   **/
  // [timer_config]
  struct Config {
    Mode mode = Mode::Normal;

    /// @brief In Hz.  Calculates the best prescale and top.
    uint32_t frequency = 0;

    ClockSelect prescale = ClockSelect::Clock64;
    /// @brief The highest value of the counter.  0 is the maximum.
    uint16_t top = 0;

    Output output_a = Output::Disconnected;
    Output output_b = Output::Disconnected;

    /// @brief Executed in the irq handler if the counter reaches the value of
    /// the unit.  In mode Ctc task_a is executed once in every period.
    Task task_a = nullptr;
    Task task_b = nullptr;
    /// @brief Executed in the irq handler if the counter overflows.
    Task task_overflow = nullptr;
  };
  // [timer_config]

  /// @brief The registers of a timer.
  template <uint8_t number>
  struct _Hardware;

  template <>
  struct _Hardware<0> {
    typedef uint8_t value_t;
    typedef PIN_OC0A pin_a;
    typedef PIN_OC0B pin_b;
    static constexpr auto irq_a = alibvr::irqs::Irq::IRQ_TIMER0_COMPA;
    static constexpr auto irq_b = alibvr::irqs::Irq::IRQ_TIMER0_COMPB;
    static constexpr auto irq_overflow = alibvr::irqs::Irq::IRQ_TIMER0_OVF;
    static auto& tccra() { return TCCR0A; }
    static auto& tccrb() { return TCCR0B; }
    static auto& tcnt() { return TCNT0; }
    static auto& ocra() { return OCR0A; }
    static auto& ocrb() { return OCR0B; }
    static auto& timsk() { return TIMSK0; }
    static auto& tifr() { return TIFR0; }
    /// @brief The position + 1 is the value of the CSnx bits.
    static constexpr ClockSelect prescales[] = {
      ClockSelect::Clock1, ClockSelect::Clock8, ClockSelect::Clock64, ClockSelect::Clock256,
      ClockSelect::Clock1024, ClockSelect::ClockTFalling, ClockSelect::ClockTRising};
  };

  template <>
  struct _Hardware<1> {
    typedef uint16_t value_t;
    typedef PIN_OC1A pin_a;
    typedef PIN_OC1B pin_b;
    static constexpr auto irq_a = alibvr::irqs::Irq::IRQ_TIMER1_COMPA;
    static constexpr auto irq_b = alibvr::irqs::Irq::IRQ_TIMER1_COMPB;
    static constexpr auto irq_overflow = alibvr::irqs::Irq::IRQ_TIMER1_OVF;
    static auto& tccra() { return TCCR1A; }
    static auto& tccrb() { return TCCR1B; }
    static auto& tcnt() { return TCNT1; }
    static auto& ocra() { return OCR1A; }
    static auto& ocrb() { return OCR1B; }
    static auto& timsk() { return TIMSK1; }
    static auto& tifr() { return TIFR1; }
    static constexpr auto& prescales = _Hardware<0>::prescales;
  };

  template <>
  struct _Hardware<2> {
    typedef uint8_t value_t;
    typedef PIN_OC2A pin_a;
    typedef PIN_OC2B pin_b;
    static constexpr auto irq_a = alibvr::irqs::Irq::IRQ_TIMER2_COMPA;
    static constexpr auto irq_b = alibvr::irqs::Irq::IRQ_TIMER2_COMPB;
    static constexpr auto irq_overflow = alibvr::irqs::Irq::IRQ_TIMER2_OVF;
    static auto& tccra() { return TCCR2A; }
    static auto& tccrb() { return TCCR2B; }
    static auto& tcnt() { return TCNT2; }
    static auto& ocra() { return OCR2A; }
    static auto& ocrb() { return OCR2B; }
    static auto& timsk() { return TIMSK2; }
    static auto& tifr() { return TIFR2; }
    static constexpr ClockSelect prescales[] = {
      ClockSelect::Clock1, ClockSelect::Clock8, ClockSelect::Clock32, ClockSelect::Clock64,
      ClockSelect::Clock128, ClockSelect::Clock256, ClockSelect::Clock1024};
  };

  constexpr bool _is_external(ClockSelect c) {
    return c == ClockSelect::ClockTFalling || c == ClockSelect::ClockTRising;
  }

  constexpr bool _counts_up_and_down(Mode mode) {
    return mode == Mode::PhaseCorrectPwm || mode == Mode::PhaseAndFrequencyCorrectPwm;
  }

  constexpr bool _is_pwm(Mode mode) { return mode != Mode::Normal && mode != Mode::Ctc; }

  struct _PrescaleAndTop {
    ClockSelect prescale = ClockSelect::ClockOff;  // Off: impossible
    uint32_t top = 0;
  };

  /// @brief Chooses the smallest possible prescale, because it has the best
  /// resolution.
  // [cpp_prescale]
  template <uint8_t number>
  consteval _PrescaleAndTop _prescale_and_top(Config config) {
    constexpr uint32_t max = std::numeric_limits<typename _Hardware<number>::value_t>::max();
    if (config.frequency == 0) {
      return {config.prescale, config.top == 0 ? max : config.top};
    }
    for (const ClockSelect prescale : _Hardware<number>::prescales) {
      if (_is_external(prescale)) continue;
      const bool up_and_down = _counts_up_and_down(config.mode);
      const uint64_t divisor =
        uint64_t(config.frequency) * static_cast<uint16_t>(prescale) * (up_and_down ? 2 : 1);
      const uint64_t ticks = (F_CPU + divisor / 2) / divisor;
      const uint64_t top = up_and_down ? ticks : ticks - 1;
      if (ticks >= 2 && top <= max) return {prescale, uint32_t(top)};
    }
    return {};
  }
  // [cpp_prescale]

  /**
   * @brief A timer.  Has only static functions.
   *
   * @tparam number 0, 1 or 2
   * @tparam config The settings.  See Config.
   **/
  template <uint8_t number, Config config>
    requires (number <= 2)
  class Timer {
    typedef _Hardware<number> Hw;
    static constexpr _PrescaleAndTop calculated = _prescale_and_top<number>(config);

  public:
    /// @brief The type of the counter: uint8_t or uint16_t
    typedef typename Hw::value_t value_t;

    /// @brief The highest value of the counter.  In pwm modes `A::set(top / 2)`
    /// switches the pin on for half of the time.
    static constexpr value_t top = calculated.top;
    static constexpr ClockSelect prescale = calculated.prescale;

  private:
    static constexpr bool max_is_top = calculated.top == std::numeric_limits<value_t>::max();
    /// @brief Other values than the predefined ones have to be stored in a
    /// register.  Timer1 has an extra one (ICR1), the other timers must use OCRnA.
    static constexpr bool top_is_predefined =
      _is_pwm(config.mode) && config.mode != Mode::PhaseAndFrequencyCorrectPwm &&
      (calculated.top == 0xFF || (number == 1 && (calculated.top == 0x1FF || calculated.top == 0x3FF)));
    static constexpr bool top_in_ocra =
      config.mode == Mode::Ctc || (number != 1 && _is_pwm(config.mode) && !top_is_predefined);
    static constexpr bool top_in_icr = number == 1 && _is_pwm(config.mode) && !top_is_predefined;

    static_assert(calculated.prescale != ClockSelect::ClockOff,
                  "This timer can't generate this frequency.  Slow frequencies need Timer1.");
    static_assert(calculated.top <= std::numeric_limits<value_t>::max(),
                  "Timer0 and Timer2 only have 8 bits: top must not be higher than 255.");
    static_assert(config.frequency == 0 || config.top == 0,
                  "Either choose a frequency, or prescale and top.");
    static_assert(config.mode != Mode::Normal || (config.frequency == 0 && max_is_top),
                  "Mode::Normal always counts to the maximum.  Use Mode::Ctc.");
    static_assert(config.mode != Mode::PhaseAndFrequencyCorrectPwm || number == 1,
                  "Only Timer1 has the mode PhaseAndFrequencyCorrectPwm.");
    static_assert(!_is_pwm(config.mode) ||
                  (config.output_a != Output::Toggle && config.output_b != Output::Toggle),
                  "Output::Toggle isn't possible in pwm modes.");
    static_assert(!_is_pwm(config.mode) || !top_in_ocra || config.output_a == Output::Disconnected,
                  "Timer0 and Timer2 need unit A for the frequency (or top).  Use output_b.");
    static_assert(number != 0 ||
                  (config.frequency == 0 && calculated.top == 0xFF && prescale == ClockSelect::Clock64 &&
                   (config.mode == Mode::Normal || config.mode == Mode::FastPwm) &&
                   !internal::is_set<config.task_overflow>),
                  "Timer0 is used by the system clock.  Only Mode::Normal and Mode::FastPwm "
                  "without frequency, prescale, top and task_overflow are possible.");

    /// @brief The value of the CSnx bits.  0 if not possible.
    static consteval uint8_t clock_select() {
      uint8_t bits = 1;
      for (const ClockSelect p : Hw::prescales) {
        if (p == prescale) return bits;
        bits++;
      }
      return 0;
    }
    static_assert(prescale == ClockSelect::ClockOff || clock_select() != 0,
                  "This timer doesn't have this prescale.");

    /// @brief The WGMnx bits.
    static consteval uint8_t waveform() {
      if (config.mode == Mode::Normal) return 0;
      if constexpr (number == 1) {
        const uint8_t size = calculated.top == 0xFF ? 1 : calculated.top == 0x1FF ? 2 : 3;
        switch (config.mode) {
          case Mode::Ctc: return 0b0100;
          case Mode::FastPwm: return top_in_icr ? 0b1110 : 0b0100 | size;
          case Mode::PhaseCorrectPwm: return top_in_icr ? 0b1010 : size;
          default: return 0b1000;
        }
      } else {
        switch (config.mode) {
          case Mode::Ctc: return 0b010;
          case Mode::FastPwm: return top_in_ocra ? 0b111 : 0b011;
          default: return top_in_ocra ? 0b101 : 0b001;
        }
      }
    }

    static constexpr uint8_t tccra =
      static_cast<uint8_t>(config.output_a) << COM1A0 |
      static_cast<uint8_t>(config.output_b) << COM1B0 | (waveform() & 0b11);
    static constexpr uint8_t tccrb = (waveform() >> 2) << WGM12;

    /// @brief 16 bit registers can't be read or written if an irq handler does
    /// the same at the same time.
    static void write(auto& reg, value_t value) {
      if constexpr (sizeof(value_t) == 1) reg = value;
      else ATOMIC_BLOCK(ATOMIC_RESTORESTATE) reg = value;
    }
    static value_t read(auto& reg) {
      if constexpr (sizeof(value_t) == 1) return reg;
      else {
        value_t value;
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) value = reg;
        return value;
      }
    }

    /// @brief One of the two compare units.
    template <bool is_a>
    struct Unit {
      /// @brief The pin which is controlled by this unit.
      typedef std::conditional_t<is_a, typename Hw::pin_a, typename Hw::pin_b> Pin;

      static auto& reg() {
        if constexpr (is_a) return Hw::ocra();
        else return Hw::ocrb();
      }

      /// @brief Sets the value the counter is compared with.
      ///
      /// In mode FastPwm with Output::NonInverting the pin is on for
      /// value + 1 ticks.  I.e. set(0) still creates a very short pulse.  Use
      /// disconnect() to really turn it off.
      static void set(value_t value) {
        static_assert(!is_a || !top_in_ocra,
                      "Unit A stores the period of this timer.  Use unit B (or set_top).");
        write(reg(), value);
      }

      static value_t get() { return read(reg()); }

      /// @brief The pin is again controlled by the normal PORT register.
      static void disconnect() {
        // Unit A and B share this register.
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) Hw::tccra() &= ~(0b11 << (is_a ? COM1A0 : COM1B0));
      }

      /// @brief Undo disconnect().
      static void connect() {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
          Hw::tccra() |= static_cast<uint8_t>(is_a ? config.output_a : config.output_b)
                         << (is_a ? COM1A0 : COM1B0);
        }
      }
    };

  public:
    typedef Unit<true> A;
    typedef Unit<false> B;

    /**
     * @brief Starts the timer, and configures the pins as outputs.
     *
     * The values of the units are not changed.  Call `A::set(...)` before
     * init() if you don't want to start with 0.
     *
     * If there is at least one task global irqs are enabled, unless
     * `ALIBVR_NO_GLOBAL_IRQ` is defined.
     **/
    static void init() {
      if constexpr (number != 0) {
        alibvr::irqs::_reserve_timer<number, alibvr::irqs::_TimerUser::Timers>();
      }
      _init();
    }

    /// @brief init() for other subsystems, which have to reserve the timer.
    static void _init() {
      if constexpr (number == 0) {
        // The clock is already running.
        Hw::tccrb() |= clock_select();
        if constexpr (config.output_b != Output::Disconnected || internal::is_set<config.task_b>) {
          alibvr::irqs::_reserve_timer0_b<false>();
        }
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) Hw::timsk() |= timsk_bits();
      } else {
        Hw::tccrb() = tccrb;  // stopped
      }
      Hw::tccra() = tccra;
      if constexpr (top_in_ocra) write(Hw::ocra(), top);
      if constexpr (top_in_icr) write(ICR1, top);  // only possible after setting the mode

      if constexpr (number != 0) {
        write(Hw::tcnt(), 0);
        Hw::tifr() = _BV(TOV1) | _BV(OCF1A) | _BV(OCF1B);  // 1 clears old irqs
        Hw::timsk() = timsk_bits();
        Hw::tccrb() = tccrb | clock_select();
      }

      if constexpr (config.output_a != Output::Disconnected) {
        A::Pin::DDR = alibvr::ports::DataDirection::Output;
      }
      if constexpr (config.output_b != Output::Disconnected) {
        B::Pin::DDR = alibvr::ports::DataDirection::Output;
      }

      if constexpr (internal::is_set<config.task_a>) alibvr::irqs::require_irq_task<Hw::irq_a>();
      if constexpr (internal::is_set<config.task_b>) alibvr::irqs::require_irq_task<Hw::irq_b>();
      if constexpr (internal::is_set<config.task_overflow>) alibvr::irqs::require_irq_task<Hw::irq_overflow>();
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        if constexpr (has_task) sei();
#     endif
    }

    /// @brief Stops counting.  Pins keep their current value.
    static void stop() {
      static_assert(number != 0, "This would stop the system clock.");
      Hw::tccrb() = tccrb;
    }

    /// @brief Continues after stop().
    static void start() { Hw::tccrb() = tccrb | clock_select(); }

    static value_t counter() { return read(Hw::tcnt()); }

    static void set_counter(value_t value) {
      static_assert(number != 0, "This would change the system clock.");
      write(Hw::tcnt(), value);
    }

    /// @brief Changes the period in mode Ctc to `value + 1` ticks.
    static void set_top(value_t value) {
      static_assert(config.mode == Mode::Ctc, "set_top() is only possible in Mode::Ctc.");
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        Hw::ocra() = value;
        // Otherwise the counter would have to count to the maximum first.
        if (Hw::tcnt() > value) Hw::tcnt() = 0;
      }
    }

    /// @brief The value for `A::set()` or `B::set()`, if the pin should be on for `us`.
    /// Calculated at compile time.
    ///
    /// Usually this is how often the counter is incremented in this time.  The phase
    /// correct modes count up and down, and the pin is on in both directions.  In those
    /// modes it is half of it.
    template <uint32_t us>
    static consteval value_t us_to_ticks() {
      static_assert(!_is_external(prescale), "The frequency of an external clock is not known.");
      constexpr uint64_t divisor = uint64_t(1000000) * static_cast<uint16_t>(prescale) *
                                   (_counts_up_and_down(config.mode) ? 2 : 1);
      constexpr uint64_t ticks = (us * uint64_t(F_CPU) + divisor / 2) / divisor;
      static_assert(ticks <= calculated.top, "This is longer than the period of the timer.");
      return ticks;
    }

    /// @brief The irqs for which this timer has a task.
    static constexpr alibvr::irqs::Irqs irqs = [] {
      alibvr::irqs::Irqs result;
      if (internal::is_set<config.task_a>) result.add(Hw::irq_a);
      if (internal::is_set<config.task_b>) result.add(Hw::irq_b);
      if (internal::is_set<config.task_overflow>) result.add(Hw::irq_overflow);
      return result;
    }();
    static constexpr bool has_task = irqs.bits != 0;

    /// @brief The irq handler, which is registered by ALIBVR_TIMER.
    static void handle(alibvr::irqs::Irq irq) {
      if constexpr (internal::is_set<config.task_a>) if (irq == Hw::irq_a) config.task_a();
      if constexpr (internal::is_set<config.task_b>) if (irq == Hw::irq_b) config.task_b();
      if constexpr (internal::is_set<config.task_overflow>) if (irq == Hw::irq_overflow) config.task_overflow();
    }

  private:
    static consteval uint8_t timsk_bits() {
      return (internal::is_set<config.task_a> ? _BV(OCIE1A) : 0) |
             (internal::is_set<config.task_b> ? _BV(OCIE1B) : 0) |
             (internal::is_set<config.task_overflow> ? _BV(TOIE1) : 0);
    }
  };

  // The position of all bits is the same for all timers.
  static_assert(COM0A0 == COM1A0 && COM2A0 == COM1A0 && COM0B0 == COM1B0 && COM2B0 == COM1B0);
  static_assert(WGM02 == WGM12 && WGM22 == WGM12 && WGM13 == WGM12 + 1);
  static_assert(OCIE0A == OCIE1A && OCIE2A == OCIE1A && OCIE0B == OCIE1B && OCIE2B == OCIE1B);
  static_assert(TOIE0 == TOIE1 && TOIE2 == TOIE1 && TOV2 == TOV1 && OCF2A == OCF1A && OCF2B == OCF1B);
}

/**
 * @brief Registers the tasks of a Timer.
 *
 * Must be used outside of functions, classes and namespaces.  Only
 * necessary if the timer has a task.
 *
 * @param ... The Timer.  Usually the name of a `typedef`.
 **/
#define ALIBVR_TIMER(...) \
  static_assert(__VA_ARGS__::has_task, "Only register timers with tasks."); \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
