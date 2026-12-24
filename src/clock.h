#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

#include "irqs.h"
#include "internal/clock_prescale.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"


/**
 * @file
 * 
 * @brief This file uses `Timer0` to provide a system clock.
 * 
 * The system clock is derived from the IO-clock and must be converted
 * to seconds.
 * 
 * Conversion functions are provided.  Try to stay with the template
 * versions, which can be calculated during compile time.  Conversion
 * of variables (with values unknown during compile time) will
 * probably include division code, which is both big and slow.
 * 
 * It is usually possible to compare the difference of 2 time instances
 * with a converted interval value:
 * 
 * Instead of (both examples in pseudocode):
 * 
 * ```
 * uint16_t clock1 = Clock;
 * // do something
 * uint16_t duration = uint16_t(Clock) - clock1;
 * if (units_to_ms(duration) > 5) // work took more than 5 ms
 * ```
 * 
 * write
 * 
 * ```
 * uint16_t clock1 = Clock;
 * // do something
 * uint16_t duration = uint16_t(Clock) - clock1;
 * if (duration > ms_to_units<5>()) // work took more than 5 ms
 * ```
 * 
 * The type of the variables must be big enough for the duration.  See the table
 * of now().
 * 
 * _Global irqs are enabled unless the macro:
 * `ALIBVR_CLOCK_NO_GLOBAL_IRQ` or `ALIBVR_NO_GLOBAL_IRQ` is
 * defined!_  By including this header directly or indirectly global
 * irqs are enabled because of a constructor function in this file!
 * The macro must be defined for all files: `-DALIBVR_NO_GLOBAL_IRQ`.
 * 
 * The clock is incremented inside the `Timer0` overflow irq handler.
 * To activate the registered irq handler add `ALIBVR_IRQS();`
 * after your `main` section.
 **/




/**
 * @brief System clock related code is in this namespace.
 **/
namespace alibvr::clock {
  
  using alibvr::internal::Tick;
  
  /**
   * @brief Counts how often `Timer0` has overflowed.
   * 
   * This variable is changed inside the `Timer0` overflow irq handler.
   * The first byte is the least significant byte.
   * 
   * The prescaler is by default set to 1/64.
   * - At 8MHz it is incremented every  2'048µs.
   * - At 1MHz it is incremented every 16'384µs.
   * 
   * When retrieving the system clock the current `Timer0` counter is
   * added.  The precision of the system clock is therefore always
   * cpu clock / prescaler.
   * 
   * Only access this variable with irqs disabled.
   **/
  // [cpp_inline_variable]
  inline constinit uint8_t _overflows[7] = {};
  // [cpp_inline_variable]
  
  /**
   * @brief Initializes `Timer0`.  Executed before `main`.
   * 
   * Prescale is set to clkIO/64 and overflow irq is enabled.
   * 
   * Global irqs are then enabled unless `ALIBVR_CLOCK_NO_GLOBAL_IRQ`
   * or `ALIBVR_NO_GLOBAL_IRQ` is defined.
   **/
  [[gnu::constructor]] static void _init() {
    static_assert(alibvr::internal::clock_prescale::Prescale == alibvr::internal::clock_select::ClockSelect::Clock64,
                  "Clock assumes prescale is 1/64 but internal/clock_prescale is different.");
    // We use timer0 (8bit).
    TCCR0B |= _BV(CS01) | _BV(CS00); // set prescaler to clkIO/64
    // if you change the prescaler here, don't forget to change internal/clock_prescale.h::NS::Prescale
    TCNT0 = 0;
    TIMSK0 |= _BV(TOIE0); // enable Timer-overflow interrupt
    alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_TIMER0_OVF>();
    
#   if !defined ALIBVR_CLOCK_NO_GLOBAL_IRQ && !defined ALIBVR_NO_GLOBAL_IRQ
      sei();
#   endif
  }
  
  /**
   * @brief Returns the current system clock in "units".
   * 
   * `now<uint16_t>()` is the same as `uint16_t(Clock)`.
   * 
   * Assuming a prescale of 1/64 the returned value overflows every:
   * 
   * |          | 1MHz             | 8MHz            | 16MHz           |
   * | -------- | ---------------- | --------------- | --------------- |
   * | uint8_t  | 16'384µs         | 2'048µs         | 1'024µs         |
   * | uint16_t | 4'194'304µs      | 524'288µs       | 262'144µs       |
   * | uint32_t | 76 hours         | 9.5 hours       | 4.8 hours       |
   * | uint64_t | 37'410'690 years | 4'676'336 years | 2'338'168 years |
   * 
   * It is therefore not guaranteed that the returned value increases
   * when calling this function multiple times.
   * 
   * However.  If you stay below the mentioned overflow duration
   * substracting an earlier return value from a later return value
   * will give you a correct time difference (in "units").
   * 
   * Also works if irqs are disabled or inside irq handlers, as long as
   * irqs aren't disabled for longer than 256 units.  (Otherwise an overflow is
   * lost, and the clock is slow.)
   **/
  // [cpp_now]
  template <Tick T>
  [[nodiscard]] inline T now() {
    if constexpr (sizeof(T) == 1) {
      return TCNT0;
    } else {
      struct { uint8_t counter; uint8_t overflows[sizeof(T) - 1]; } bytes;
      bool overflow_pending;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        __builtin_memcpy(bytes.overflows, _overflows, sizeof(T) - 1);
        // The timer might have overflowed, but the irq handler couldn't run
        // yet, because irqs are disabled.
        overflow_pending = TIFR0 & _BV(TOV0);
        bytes.counter = TCNT0;
        // Or it has overflowed since the last line.  If the counter is 255 it
        // overflowed after we have read the counter.
        if ((TIFR0 & _BV(TOV0)) && bytes.counter != 0xFF) overflow_pending = true;
      }
      const T units = std::bit_cast<T>(bytes);
      return overflow_pending ? units + 256 : units;
    }
  }
  // [cpp_now]
  
  /**
   * @brief Type of the variable Clock.
   * 
   * This class is empty and only provides a cast operator to all types
   * supported by now().
   **/
  // [cpp_clock]
  struct _Clock {
    template <Tick T>
    operator T() const { return now<T>(); }
  };
  
  inline constexpr _Clock Clock{};
  // [cpp_clock]
  
  /**
   * @brief This is the Timer0 Overflow handler, which increments the
   * system clock.
   **/
  // [cpp_clock_irq]
  template <unsigned... I>
  inline void _increment(std::index_sequence<I...>) {
    // Increment the first byte.  Only if it becomes 0, continue with the
    // second one, and so on.
    (void) (... && (++_overflows[I] == 0));
  }
  
  inline void _overflow_irq_task() {
    _increment(std::make_index_sequence<sizeof(_overflows)>());
  }
  // [cpp_clock_irq]
}

ALIBVR_IRQ_TASK(TIMER0_OVF, alibvr::clock::_overflow_irq_task);

namespace alibvr::clock {
  
  /// @brief Export of `alibvr::internal::clock_select::ClockSelect`
  typedef alibvr::internal::clock_select::ClockSelect ClockSelect;
  
  /**
   * @brief `value * numerator / denominator`.  Only the result must fit into
   * 32 bits.
   * 
   * The fraction is reduced at compile time.  If possible the slow 64bit
   * division is avoided.
   **/
  // [cpp_scale]
  template <uint64_t numerator, uint64_t denominator, Tick T>
  constexpr uint32_t _scale(T value) {
    constexpr uint64_t divisor = std::gcd(numerator, denominator);
    constexpr uint64_t n = numerator / divisor;
    constexpr uint64_t d = denominator / divisor;
    constexpr uint64_t max_product = std::numeric_limits<T>::max() * n;
    if constexpr (max_product / n == std::numeric_limits<T>::max() &&
                  max_product <= std::numeric_limits<uint32_t>::max()) {
      return value * static_cast<uint32_t>(n) / static_cast<uint32_t>(d);
    } else {
      return value * n / d;
    }
  }
  // [cpp_scale]
  
  /// @brief The same for constants.  Verifies the result.
  template <uint64_t numerator, uint64_t denominator, uint32_t value>
  consteval uint32_t _scale_constant() {
    static_assert(value * numerator / denominator <= std::numeric_limits<uint32_t>::max(),
                  "This duration is too long.  The result doesn't fit into 32 bits.");
    return _scale<numerator, denominator>(value);
  }
  
  /// @brief A duration must not become 0 by accident.
  template <uint64_t numerator, uint64_t denominator, uint32_t time>
  consteval uint32_t _to_units() {
    static_assert(time == 0 || time * numerator >= denominator,
                  "This duration is shorter than one unit of the clock (64 cycles).");
    return _scale_constant<numerator, denominator, time>();
  }
  
  /**
   * @brief Convert ms to "units".
   * 
   * All inputs are template arguments and the function is `consteval`.
   * It is guaranteed that the compiler calculates everything during compile
   * time.
   * 
   * If the result doesn't fit into the type of your variable the compiler
   * will warn you:
   * 
   * `uint16_t pause = ms_to_units<1000>();` is too long for 8 MHz.
   * 
   * Compiling fails if the result doesn't fit into 32 bits, or if the duration is
   * shorter than one unit.
   * 
   * @tparam time The time duration in ms, which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  // [cpp_ms_to_units]
  template <uint32_t time, ClockSelect prescale = alibvr::internal::clock_prescale::Prescale>
  consteval uint32_t ms_to_units() {
    return _to_units<F_CPU, 1000 * uint64_t(prescale), time>();
  }
  // [cpp_ms_to_units]
  
  /**
   * @brief Convert µs to "units".  See ms_to_units().
   * 
   * @tparam time The time duration in µs, which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  template <uint32_t time, ClockSelect prescale = alibvr::internal::clock_prescale::Prescale>
  consteval uint32_t us_to_units() {
    return _to_units<F_CPU, 1000000 * uint64_t(prescale), time>();
  }
  
  /**
   * @brief Convert "units" to ms.  See ms_to_units().
   * 
   * @tparam units The units which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  template <uint32_t units, ClockSelect prescale = alibvr::internal::clock_prescale::Prescale>
  consteval uint32_t units_to_ms() {
    return _scale_constant<1000 * uint64_t(prescale), F_CPU, units>();
  }
  
  /**
   * @brief Convert "units" to µs.  See ms_to_units().
   * 
   * @tparam units The units which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  template <uint32_t units, ClockSelect prescale = alibvr::internal::clock_prescale::Prescale>
  consteval uint32_t units_to_us() {
    return _scale_constant<1000000 * uint64_t(prescale), F_CPU, units>();
  }
  
#define _ALIBVR_USE_TEMPLATE_VERSION \
  "If possible use the template version.  " \
  "This function probably bloats your code and might be very slow"
  
  // Those versions can't verify if the result fits into 32 bits.
  
  /**
   * @brief Convert ms to "units".
   * 
   * @deprecated Use template versions if possible.
   * 
   * @param time The time duration in ms, which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  template <ClockSelect prescale = alibvr::internal::clock_prescale::Prescale, Tick T>
  [[deprecated(_ALIBVR_USE_TEMPLATE_VERSION)]]
  inline uint32_t ms_to_units(T time) {
    return _scale<F_CPU, 1000 * uint64_t(prescale)>(time);
  }
  
  /**
   * @brief Convert µs to "units".
   * 
   * @deprecated Use template versions if possible.
   * 
   * @param time The time duration in µs, which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  template <ClockSelect prescale = alibvr::internal::clock_prescale::Prescale, Tick T>
  [[deprecated(_ALIBVR_USE_TEMPLATE_VERSION)]]
  inline uint32_t us_to_units(T time) {
    return _scale<F_CPU, 1000000 * uint64_t(prescale)>(time);
  }
  
  /**
   * @brief Convert "units" to ms.
   * 
   * @deprecated Use template versions if possible.
   * 
   * @param units The time duration in units, which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  template <ClockSelect prescale = alibvr::internal::clock_prescale::Prescale, Tick T>
  [[deprecated(_ALIBVR_USE_TEMPLATE_VERSION)]]
  inline uint32_t units_to_ms(T units) {
    return _scale<1000 * uint64_t(prescale), F_CPU>(units);
  }
  
  /**
   * @brief Convert "units" to µs.
   * 
   * @deprecated Use template versions if possible.
   * 
   * @param units The time duration in units, which should be converted.
   * @tparam prescale The prescale for `Timer0`.
   **/
  template <ClockSelect prescale = alibvr::internal::clock_prescale::Prescale, Tick T>
  [[deprecated(_ALIBVR_USE_TEMPLATE_VERSION)]]
  inline uint32_t units_to_us(T units) {
    return _scale<1000000 * uint64_t(prescale), F_CPU>(units);
  }
#undef _ALIBVR_USE_TEMPLATE_VERSION
  
  
  // [cpp_too_long]
  /// @brief Never defined.  The compiler prints the text if it isn't able to remove
  /// the call.
  [[gnu::error("this duration is too long for the type of previous_clock: "
               "use uint16_t, uint32_t or uint64_t")]]
  void _duration_is_too_long();
  // [cpp_too_long]
  
  /**
   * @brief Calculate if the difference between previous_clock and
   *   current_clock is bigger than duration.
   * 
   * This function will return a correct result, even if Clock has
   * wrapped around.  The clock type T must be big enough:  a `uint8_t` can never
   * be bigger than 1000.  Compiling fails if duration is a constant, and too long.
   * 
   * Call it often enough:  after T has wrapped around completely, the function
   * returns false again.
   * 
   * Unless you have multiple comparisons with different durations,
   * use the simpler duration_passed function, which only requires
   * previous_clock.
   * 
   * @param previous_clock The clock value (in "units") to which
   *   duration is added.  It is ok if previous_clock equals
   *   current_clock.
   * @param current_clock The clock value (in "units") which should be
   *   farther in the future than previous_clock + duration for this
   *   function to return true.
   * @param duration The duration in "units" which should pass since
   *   previous_clock.  See ms_to_units and us_to_units.
   **/
  // [cpp_duration_passed]
  template <Tick T, typename U>
  [[gnu::always_inline]] constexpr bool duration_passed(T previous_clock, T current_clock, U duration) {
    if (__builtin_constant_p(duration) && duration >= std::numeric_limits<T>::max()) {
      _duration_is_too_long();
    }
    // The cast is necessary, because C++ calculates with int if T is uint8_t:
    // 4 - 250 would be -246 instead of 10.
    return static_cast<T>(current_clock - previous_clock) > duration;
  }
  // [cpp_duration_passed]
  
  /**
   * @brief Calculate if duration has passed since previous_clock.
   * 
   * This function will return a correct result, even if Clock has
   * wrapped around.  See duration_passed(T, T, U) for the type of
   * previous_clock.
   * 
   * To wait: `uint16_t prev = Clock; while (!duration_passed(prev, duration));`
   * 
   * @param previous_clock The clock value (in "units") to which
   *   duration is added.
   * @param duration The duration in "units" which should pass since
   *   previous_clock.  See ms_to_units and us_to_units.
   **/
  template <Tick T, typename U>
  [[gnu::always_inline]] inline bool duration_passed(T previous_clock, U duration) {
    return duration_passed(previous_clock, now<T>(), duration);
  }
  
  /**
   * @brief Calculate if target system clock has been reached.
   * 
   * In order for this function to work correctly the type of
   * target_clock (which is a template argument) must be big enough:
   * 
   * *The type of target_clock must be big enough to represent
   * `previous_clock - clock`.*
   * 
   * The maximum values uint8_t, uint16_t, uint32_t and uint64_t can
   * represent are:
   * 
   * |          | 1MHz             | 8MHz            | 16MHz           |
   * | -------- | ---------------- | --------------- | --------------- |
   * | uint8_t  | 16.384 ms        | 2.048 ms        | 1.024 ms        |
   * | uint16_t | 4.19 s           | 0.52 s          | 0.26 s          |
   * | uint32_t | 76 hours         | 9.5 hours       | 4.8 hours       |
   * | uint64_t | 37'410'690 years | 4'676'336 years | 2'338'168 years |
   * 
   * The previous_clock is necessary because all clock operations
   * assume that the system clock may wrap.
   * 
   * clock_reached uses the same type for the system clock as the type
   * of target_clock (which is a template argument).
   * 
   * The previous_clock argument allows us to determine if the system
   * clock has wrapped.  If the system clock is smaller than
   * previous_clock wrapping has occured.
   * 
   * Notice that target_clock may also be a wrapped value.  This means
   * that target_clock may be smaller than previous_clock.
   * 
   * Simply imagine an infinite time line.
   * To get a specific time instance, take the value modulo the size of
   * the target_clock type.
   * 
   * For instance the system clock value 300 and the target_clock
   * type uint8_t would result in `300 % 256`, which is 44.
   * 
   * The 64bit version is optimized and ignores previous_clock.
   * 
   * @tparam T The type size used for clock comparisons.
   * @param clock The system clock value we should compare target to.
   * @param previous_clock Used to disambiguate wrapped clock values.
   *                       (See function description.)
   * @param target_clock The target system clock value.
   **/
  /*
   * There are 3 cases when we have reached the clock:
   * (1) --p--t--c-- (i.e. prev smaller than target, target smaller than clock)
   * current clock is higher than target.  As prev is smaller than target, we
   * passed the target.
   * 
   * (2) -t-c-----p-
   * Same analysis as prev. case.  Except that we have wrapped.
   * 
   * (3) -c-----p-t-
   * In this case only clock has wrapped.
   */
  template <Tick T>
  constexpr bool clock_reached(T clock, T previous_clock, T target_clock) {
    if constexpr (sizeof(T) == 8) {
      return target_clock <= clock;  // Will never wrap.
    } else if (target_clock <= clock) {
      return previous_clock <= target_clock || clock < previous_clock; // (1) & (2)
    } else {
      return previous_clock <= target_clock && previous_clock > clock; // (3)
    }
  }
  
  /**
   * @brief Calculate if target system clock has been reached.
   * 
   * This function uses the current system clock as clock value and
   * the current clock minus half the size of T as previous_clock.
   * 
   * E.g. if T is uint8_t the current system clock minus 128 is used
   * as previous clock.
   * 
   * The type of target_clock must be big enough:  the target must be closer than
   * _half_ of the durations listed at
   * clock_reached(T clock, T previous_clock, T target_clock).
   * 
   * The compiler can't verify this:  `now<uint16_t>() + ms_to_units<1000>()` is
   * wrong for 8 MHz, but there is no warning.  Use `uint32_t` if in doubt.
   * 
   * @tparam T The type size used for clock comparisons.
   * @param target_clock The target system clock value.
   **/
  template <Tick T>
  inline bool clock_reached(T target_clock) {
    const T current = now<T>();
    const T previous = current - std::numeric_limits<T>::max() / 2;
    return clock_reached(current, previous, target_clock);
  }
}
