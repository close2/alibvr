#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#include "internal/config.h"
#include "internal/meta.h"

/**
 * @file
 *
 * @brief Register functions which are executed when an interrupt occurs.
 *
 * @snippet{trimleft} example_irq.cpp irq_task
 *
 * It is possible to register more than one irq task for the same irq.
 * They are executed in the order of their registration.
 *
 * `ALIBVR_IRQS();` must be added once, at the end of your main .cpp file.
 * It generates the interrupt handlers for all irqs with at least one irq
 * task.  All irq tasks must be registered above it, in the same file or in a
 * header file included by it.  Otherwise linking fails with:
 * `undefined reference to ALIBVR_IRQS_is_missing__add_it_...` or
 * `undefined reference to ALIBVR_IRQ_TASK_in_line_..._must_be_above_...`
 *
 * Irqs without any irq task are handled by avr-libc, which by default
 * jumps to address 0.  See `BADISR_vect` in the documentation of avr-libc
 * if you want to change this.
 *
 * How this works is explained in cpp/registration.md
 **/

/**
 * @brief Irq related code is in this namespace.
 **/
namespace alibvr::irqs {

  /// @brief All irqs of the Atmega 328.  The value is the number of the
  /// interrupt vector.
  ///
  /// The names have a prefix, because `INT0`, `ADC`,... are avr-libc macros.
  enum class Irq : uint8_t {
    IRQ_INT0 = 1,
    IRQ_INT1,
    IRQ_PCINT0,
    IRQ_PCINT1,
    IRQ_PCINT2,
    IRQ_WDT,
    IRQ_TIMER2_COMPA,
    IRQ_TIMER2_COMPB,
    IRQ_TIMER2_OVF,
    IRQ_TIMER1_CAPT,
    IRQ_TIMER1_COMPA,
    IRQ_TIMER1_COMPB,
    IRQ_TIMER1_OVF,
    IRQ_TIMER0_COMPA,
    IRQ_TIMER0_COMPB,
    IRQ_TIMER0_OVF,
    IRQ_SPI_STC,
    IRQ_USART_RX,
    IRQ_USART_UDRE,
    IRQ_USART_TX,
    IRQ_ADC,
    IRQ_EE_READY,
    IRQ_ANALOG_COMP,
    IRQ_TWI,
    IRQ_SPM_READY
  };
  inline constexpr uint8_t _irq_count = 25;
  static_assert(_VECTORS_SIZE / 4 == _irq_count + 1,
                "alibvr only supports the Atmega 328.  Use -mmcu=atmega328p.");

  /// @brief More than one irq.  Allows a subsystem to handle all its irqs with
  /// a single irq task.
  struct Irqs {
    uint32_t bits = 0;

    constexpr Irqs& add(Irq irq) {
      bits |= uint32_t(1) << static_cast<uint8_t>(irq);
      return *this;
    }
    constexpr bool operator==(Irq irq) const {
      return bits & (uint32_t(1) << static_cast<uint8_t>(irq));
    }
  };

  /// @brief An irq task is either `void f()` or `void f(Irq)`.
  // [cpp_irq_task]
  template <auto F>
  concept IrqTask = requires { F(); } || requires (Irq irq) { F(irq); };
  // [cpp_irq_task]

  /// @brief One registration.  ALIBVR_IRQ_TASK specializes this template.
  template <typename Here, unsigned N>
  struct _Slot {
    static constexpr bool used = false;
    static constexpr bool remember_irqs = false;
  };

  /// @brief Has an irq been handled since the last call to
  /// _clear_has_occurred()?  Only works if a slot has set remember_irqs.
  ///
  /// GPIOR0 is a register without any function.  Changing one of its bits
  /// is a single instruction, which doesn't need any other register.
  inline bool _has_occurred() { return GPIOR0 & _BV(0); }
  inline void _clear_has_occurred() { GPIOR0 &= ~_BV(0); }

  template <typename Slot>
  consteval bool _handles(Irq irq) {
    if constexpr (Slot::used) return Slot::irq == irq;
    else return false;
  }

  /// @brief Defines the symbol, which is needed by ALIBVR_IRQ_TASK.  See
  /// alibvr::tasks::_mark_as_executed().
  template <unsigned N, unsigned line>
  [[gnu::always_inline]] inline void _mark_as_handled() {
    asm volatile(
      ".ifndef ALIBVR_IRQ_TASK_in_line_%c1_must_be_above_ALIBVR_IRQS__number_%c0\n\t"
      ".weak ALIBVR_IRQ_TASK_in_line_%c1_must_be_above_ALIBVR_IRQS__number_%c0\n\t"
      ".set ALIBVR_IRQ_TASK_in_line_%c1_must_be_above_ALIBVR_IRQS__number_%c0, 0\n\t"
      ".endif"
      :: "n" (N), "n" (line));
  }

  template <Irq irq, typename Slot>
  inline void _exec() {
    if constexpr (_handles<Slot>(irq)) {
      constexpr auto f = Slot::task;
      _mark_as_handled<Slot::number, Slot::line>();
      static_assert(IrqTask<f>, "An irq task must be callable as f() or f(Irq).");
      if constexpr (requires { f(irq); }) f(irq);
      else f();
    }
  }

  /**
   * @brief Fails to link if no irq task is registered for irq.
   *
   * Used by subsystems which enable an irq:  without a handler the avr
   * would restart as soon as the irq occurs.
   *
   * The reference is stored in a section which isn't copied to the avr.
   * ("R" = retain:  otherwise -Wl,--gc-sections would remove the check.)
   **/
  template <Irq irq>
  [[gnu::always_inline]] inline void require_irq_task() {
    asm volatile(
      ".pushsection .alibvr.checks,\"R\",@progbits\n\t"
      ".word alibvr_no_irq_task_registered_for_vector_%c0\n\t"
      ".popsection"
      :: "n" (static_cast<uint8_t>(irq)));
  }

  /**
   * @brief Two subsystems need the compare unit B of `Timer0`:
   * ALIBVR_SLEEP_IF_IDLE and `timers::Timer<0, ...>`.  Prints an error if
   * both are used.
   **/
  template <bool for_sleeping>
  [[gnu::always_inline]] inline void _reserve_timer0_b() {
    asm volatile(
      ".ifdef alibvr_timer0_b_%c1\n\t"
      ".error \"Unit B of Timer0 is needed by ALIBVR_SLEEP_IF_IDLE.  Use another timer or unit.\"\n\t"
      ".endif\n\t"
      ".set alibvr_timer0_b_%c0, 1"
      :: "n" (for_sleeping), "n" (!for_sleeping));
  }

  /// @brief Everything which needs a complete timer.  See _reserve_timer().
  enum class _TimerUser : uint8_t { Timers = 1, Servos, InputCapture, Infrared, Stepper };

  /// @brief Prints an error if two different subsystems use the same timer.
  template <uint8_t number, _TimerUser user>
  [[gnu::always_inline]] inline void _reserve_timer() {
    asm volatile(
      ".ifdef alibvr_timer%c0_user\n\t"
      ".if alibvr_timer%c0_user - %c1\n\t"
      ".error \"Timer%c0 is used by two subsystems.  README_TIMERS.md lists which ones need it.\"\n\t"
      ".endif\n\t"
      ".else\n\t"
      ".set alibvr_timer%c0_user, %c1\n\t"
      ".endif"
      :: "n" (number), "n" (static_cast<uint8_t>(user)));
  }

#pragma GCC diagnostic push
  // gcc wants handlers to be called __vector_*.  See the asm code below.
#pragma GCC diagnostic ignored "-Wmisspelled-isr"
  // [cpp_vector]
  template <Irq irq, typename... Slots>
  struct _Vector {
    [[gnu::signal, gnu::used]] static void handler() {
      // The linker needs a function called __vector_<number>.  A template
      // can't choose its name, but it can tell the assembler to add one.
      asm volatile(
        ".global __vector_%c0\n\t"
        ".set __vector_%c0, %x1\n\t"
        ".global alibvr_no_irq_task_registered_for_vector_%c0\n\t"
        ".set alibvr_no_irq_task_registered_for_vector_%c0, 0"
        :: "n" (static_cast<uint8_t>(irq)), "s" (&handler));
      if constexpr ((Slots::remember_irqs || ...)) GPIOR0 |= _BV(0);
      (_exec<irq, Slots>(), ...);
    }
  };
  // [cpp_vector]
#pragma GCC diagnostic pop

  // Mentioning the handler is enough for the compiler to generate it.
  template <Irq irq, typename... Slots>
  consteval void _generate_vector() {
    if constexpr ((_handles<Slots>(irq) || ...)) {
      (void) &_Vector<irq, Slots...>::handler;
    }
  }

  template <typename Here, unsigned... Slot, unsigned... irq>
  consteval bool _generate_vectors(std::index_sequence<Slot...>, std::index_sequence<irq...>) {
    (_generate_vector<static_cast<Irq>(irq + 1), _Slot<Here, Slot>...>(), ...);
    return true;
  }
}

/**
 * @brief Register a function which is executed when an irq occurs.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param name The irq without IRQ_.  For instance `INT0`.  See irqs::Irq.
 * @param ... The function: `void f()` or `void f(irqs::Irq)`.
 **/
#define ALIBVR_IRQ_TASK(name, ...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, alibvr::irqs::Irq::IRQ_##name, __VA_ARGS__)

// The additional step replaces __COUNTER__ and __LINE__ with numbers.
#define _ALIBVR_IRQ_TASK(...) _ALIBVR_IRQ_SLOT(__VA_ARGS__)

#define _ALIBVR_IRQ_SLOT(n, l, i, ...) \
  _ALIBVR_LINK_CHECK(ALIBVR_IRQS_is_missing__add_it_to_the_end_of_your_main_file); \
  _ALIBVR_LINK_CHECK(ALIBVR_IRQ_TASK_in_line_##l##_must_be_above_ALIBVR_IRQS__number_##n); \
  template <> \
  struct alibvr::irqs::_Slot<alibvr::internal::here, n> { \
    static constexpr bool used = true; \
    static constexpr bool remember_irqs = false; \
    static constexpr unsigned number = n; \
    static constexpr unsigned line = l; \
    static constexpr auto irq = i; \
    static constexpr auto task = __VA_ARGS__; \
  }

/**
 * @brief Generates all necessary interrupt handlers.
 *
 * Must be used once in a program, after all irq tasks have been
 * registered.  (I.e. at the end of your main .cpp file.)
 **/
#define ALIBVR_IRQS() \
  asm(".global ALIBVR_IRQS_is_missing__add_it_to_the_end_of_your_main_file\n\t" \
      ".set ALIBVR_IRQS_is_missing__add_it_to_the_end_of_your_main_file, 0"); \
  static_assert(alibvr::irqs::_generate_vectors<alibvr::internal::here>( \
    std::make_index_sequence<__COUNTER__>(), \
    std::make_index_sequence<alibvr::irqs::_irq_count>()))
