#pragma once

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>

#include "clock.h"
#include "irqs.h"
#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 * 
 * @brief This file provides an elegant way to register tasks and execute
 * them in your main loop.
 * 
 * There is no central place where tasks have to be listed.
 * 
 * The tasks subsystem may be consideres as a very rudimentary
 * OS-replacement.
 * 
 * AVRs commonly have to perform multiple tasks.
 * 
 * Simply write a task and register it.  It is even possible to register
 * tasks in header files.
 * 
 * A task is simply a function which accepts one argument: the current
 * system clock.
 * 
 * ALIBVR_EXEC_TASKS (see below) will always call tasks (functions) which
 * return void.
 * 
 * Those void tasks should only be used for tasks which are executed
 * after an irq event.  (Think of those tasks as the second half of an
 * irq handler.)  This is important if you want the tasks subsystem to
 * put the avr to sleep.
 *
 * If a tasks returns a number, the number is considers to be time
 * units.  The task is then ignored until this many time units have
 * passed since the last _start_ of the task.
 * 
 * This means if you want your task/function to execute every second
 * and your function is long and takes 200ms you should return
 * ms_to_units<1000>() and not ms_to_units<800>()!
 * 
 * @snippet{trimleft} task_examples.cpp one_sec_task
 * 
 * If the task is not executed in time (because other tasks take too long)
 * it is executed as soon as possible.  This only works, if ALIBVR_EXEC_TASKS isn't
 * blocked for longer than 0.26 s at 16 MHz (`uint8_t` tasks), or 4.8 hours (all
 * others).
 * 
 * Tasks must be registered in your main .cpp file or in a header file which
 * is included by it.  How this works is explained in
 * cpp/registration.md
 * 
 * A tasks which always returns 0 will never be ignored by ALIBVR_EXEC_TASKS
 * and called every time.  (Similar to void tasks.)  It will also
 * prevent the tasks subsystem to put the avr to sleep.
 * 
 * Add `ALIBVR_SLEEP_IF_IDLE();` to put the avr to sleep while no task is
 * due.
 **/



/**
 * @brief Task subsystem related code is (usually) in this namespace.
 **/
namespace alibvr::tasks {
  using alibvr::internal::Tick;
  
  /// @brief Extracts the types of a task.  T is `return type`, C the type of
  /// the clock value.
  // [cpp_task_types]
  template <typename F>
  struct _TaskTypes;
  
  template <typename T, Tick C>
    requires std::same_as<T, void> || std::same_as<T, C>
  struct _TaskTypes<T (*)(C)> {
    typedef C clock_t;
    static constexpr bool returns_pause = !std::is_same_v<T, void>;
  };
  
  /// @brief Every function with one of those signatures:
  /// `void f(T)` or `T f(T)` where T is `uint8_t`,... `uint64_t`.
  template <auto F>
  concept Task = requires { typename _TaskTypes<decltype(+F)>::clock_t; };
  // [cpp_task_types]
  
  /// @brief One registration.  ALIBVR_TASK specializes this template.
  // [cpp_slot]
  template <typename Here, unsigned N>
  struct _Slot {
    static constexpr bool used = false;
    static constexpr bool sleep_if_idle = false;
  };
  // [cpp_slot]
  
  /// @brief When the task was started and how long it wants to pause.
  /// Every Slot has its own variables.
  // [cpp_state]
  template <typename Slot, Tick clock_t>
  struct _State {
    // One size bigger.  Otherwise the clock might wrap around before somebody
    // notices that the pause is over.
    typedef std::conditional_t<sizeof(clock_t) == 1, uint16_t,
            std::conditional_t<sizeof(clock_t) == 2, uint32_t, clock_t>> wide_t;
    static inline constinit wide_t start = 0;
    static inline constinit clock_t pause = 0;
  };
  // [cpp_state]
  
  /// @brief Executes one task if it is due.
  // [cpp_exec]
  template <typename Slot>
  inline void _exec() {
    if constexpr (Slot::used) {
      constexpr auto task = Slot::task;
      static_assert(Task<task>,
                    "A task must be a function `void f(T)` or `T f(T)`, where T is "
                    "uint8_t, uint16_t, uint32_t or uint64_t.");
      typedef _TaskTypes<decltype(+task)> Types;
      typedef typename Types::clock_t clock_t;
      Slot::check_ok();
      
      if constexpr (Types::returns_pause) {
        typedef _State<Slot, clock_t> State;
        typedef typename State::wide_t wide_t;
        const wide_t now = alibvr::clock::now<wide_t>();
        if (static_cast<wide_t>(now - State::start) >= State::pause) {
          State::start = now;
          State::pause = task(static_cast<clock_t>(now));
        }
      } else {
        task(alibvr::clock::now<clock_t>());
      }
    }
  }
  // [cpp_exec]
  
  /// @brief The number of units until the task is due.  255 if it is longer,
  /// or if Slot doesn't contain a task which returns a pause.
  template <typename Slot>
  inline uint8_t _units_until_due() {
    if constexpr (Slot::used) {
      typedef _TaskTypes<decltype(+Slot::task)> Types;
      if constexpr (Types::returns_pause) {
        typedef _State<Slot, typename Types::clock_t> State;
        typedef typename State::wide_t wide_t;
        const wide_t elapsed = alibvr::clock::now<wide_t>() - State::start;
        if (elapsed >= State::pause) return 0;
        const wide_t remaining = State::pause - elapsed;
        return remaining > 255 ? 255 : remaining;
      }
    }
    return 255;
  }
  
  /**
   * @brief Sleeps until the next irq, or until the next task is due.
   * 
   * Does nothing if an irq has occurred since the tasks have been started,
   * because it might have created work for one of the void tasks.
   * 
   * The overflow irq of `Timer0` wakes the avr regularly.  The second
   * compare unit of `Timer0` (OCR0B) is used if a task is due earlier.
   * 
   * If the adc is turned on, entering the sleep mode starts a conversion (chapter
   * "Idle Mode" of the datasheet).  The task of the adc would get results nobody
   * has asked for, and wake the avr again.  Therefore we only sleep if the adc is
   * turned off, or already busy.
   **/
  template <typename... Slots>
  inline void _sleep() {
    alibvr::irqs::_reserve_timer0_b<true>();
    if (!(SREG & _BV(SREG_I))) return;  // Nothing could wake us.
    
    cli();
    const uint8_t before = TCNT0;
    uint8_t units = 255;
    ([&] {
      const uint8_t u = _units_until_due<Slots>();
      if (u < units) units = u;
    }(), ...);
    
    if (units == 255) {
      TIMSK0 &= ~_BV(OCIE0B);
    } else {
      // The flag of an old compare match might still be set.  In this case we
      // wake up immediately, and only sleep the next time.
      OCR0B = before + units;
      TIMSK0 |= _BV(OCIE0B);
    }
    
    // Has the time already passed while we have been calculating?
    const bool is_due = static_cast<uint8_t>(TCNT0 - before) >= units;
    const bool would_start_adc = (ADCSRA & (_BV(ADEN) | _BV(ADSC))) == _BV(ADEN);
    if (!is_due && !would_start_adc && !alibvr::irqs::_has_occurred()) {
      SMCR = _BV(SE);  // Mode idle: only the cpu is stopped.
      // The instruction after sei() is always executed before any irq.  An
      // irq can therefore not sneak in between and be missed.
      sei();
      sleep_cpu();
      SMCR = 0;
    }
    sei();
  }
  
  // [cpp_exec_all]
  template <typename Here, unsigned... N>
  inline void _exec_all(std::index_sequence<N...>) {
    if constexpr ((_Slot<Here, N>::sleep_if_idle || ...)) {
      alibvr::irqs::_clear_has_occurred();
      (_exec<_Slot<Here, N>>(), ...);
      _sleep<_Slot<Here, N>...>();
    } else {
      (_exec<_Slot<Here, N>>(), ...);
    }
  }
  // [cpp_exec_all]
}

/**
 * @brief Register a task.
 * 
 * Must be used outside of functions, classes and namespaces.
 * 
 * @snippet{trimleft} task_examples.cpp one_sec_task
 * 
 * @param ... The task.  Every function which fulfills the concept
 *   tasks::Task.  Lambdas are possible as well.
 **/
// [cpp_alibvr_task]
#define ALIBVR_TASK(...) _ALIBVR_TASK(__COUNTER__, __LINE__, __VA_ARGS__)

// `##` uses its arguments as they are written.  Without this additional step
// the name would contain "__LINE__" instead of the number.
#define _ALIBVR_TASK(...) _ALIBVR_TASK_SLOT(__VA_ARGS__)

#define _ALIBVR_TASK_SLOT(n, l, ...) \
  _ALIBVR_LINK_CHECK(_ALIBVR_MUST_BE_ABOVE(l, "ALIBVR_EXEC_TASKS()")); \
  template <> \
  struct alibvr::tasks::_Slot<alibvr::internal::here, n> { \
    static constexpr bool used = true; \
    static constexpr bool sleep_if_idle = false; \
    static constexpr auto task = __VA_ARGS__; \
    [[gnu::always_inline]] static inline void check_ok() { \
      _ALIBVR_LINK_CHECK_OK(_ALIBVR_MUST_BE_ABOVE(l, "ALIBVR_EXEC_TASKS()")); \
    } \
  }
// [cpp_alibvr_task]

/**
 * @brief ALIBVR_EXEC_TASKS() puts the avr to sleep if no task is due.
 * 
 * Must be used outside of functions, classes and namespaces, above
 * `ALIBVR_EXEC_TASKS()`.
 * 
 * The avr sleeps in idle mode:  the cpu is stopped, but all timers, the
 * uart, the adc,... continue to work.  Every irq wakes the avr, and all
 * void tasks are then executed.
 * 
 * - A task which returns 0 prevents sleeping.
 * - Void tasks don't prevent sleeping.  They must only be used to react
 *   to irqs.  (See the description of this file.)
 * - The avr is never asleep for longer than one `Timer0` overflow: 256
 *   units (2ms at 8MHz).
 * - The avr doesn't sleep while the adc is turned on, but idle:  entering the sleep
 *   mode would start a conversion.  Call `turn_off()` of your Adc after the last
 *   conversion.
 * - Your own `ISR(...)`s wake the avr too, but if one of them occurs
 *   exactly between the last void task and going to sleep, the void
 *   tasks are only executed after the next irq.  This can't happen with
 *   irq handlers registered with ALIBVR_IRQ_TASK.
 * - Bit 0 of the register GPIOR0 and the compare unit B of `Timer0` are used
 *   by alibvr.
 **/
#define ALIBVR_SLEEP_IF_IDLE() \
  ALIBVR_IRQ_TASK(TIMER0_COMPB, [] {}); \
  _ALIBVR_SLEEP_IF_IDLE(__COUNTER__)

#define _ALIBVR_SLEEP_IF_IDLE(n) \
  template <> \
  struct alibvr::tasks::_Slot<alibvr::internal::here, n> { \
    static constexpr bool used = false; \
    static constexpr bool sleep_if_idle = true; \
  }; \
  template <> \
  struct alibvr::irqs::_Slot<alibvr::internal::here, n> { \
    static constexpr bool used = false; \
    static constexpr bool remember_irqs = true; \
  }

/**
 * @brief Executes all tasks, which are due, in the order of their
 * registration.  Usually called in an endless loop in `main`.
 * 
 * Tasks which are registered after this line, or in another .cpp file,
 * can't be executed.  In this case linking fails with:
 * `undefined reference to line ... of ... must be above ALIBVR_EXEC_TASKS()`
 * 
 * This has to be a macro, because `__COUNTER__` must be evaluated here.
 **/
// [cpp_exec_tasks]
#define ALIBVR_EXEC_TASKS() \
  alibvr::tasks::_exec_all<alibvr::internal::here>(std::make_index_sequence<__COUNTER__>())
// [cpp_exec_tasks]
