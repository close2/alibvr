#pragma once

#include "clock.h"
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
 * ```
+++ONE_SEC_TASK[^, * ]+++
 * ```
 * 
 * If the task is not executed in time (because other tasks take too long)
 * it is executed as soon as possible.
 * 
 * Tasks must be registered in your main .cpp file or in a header file which
 * is included by it.  How this works is explained in
 * cpp/registration.md
 * 
 * A tasks which always returns 0 will never be ignored by ALIBVR_EXEC_TASKS
 * and called every time.  (Similar to void tasks.)  It will also
 * prevent the tasks subsystem to put the avr to sleep.
 **/



/**
 * @brief Task subsystem related code is (usually) in this namespace.
 **/
namespace alibvr::tasks {
  using alibvr::internal::Tick;
  
  /// @brief Extracts the types of a task.  T is `return type`, C the type of
  /// the clock value.
  // «CPP_TASK_TYPES[^  ,]»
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
  /*¤*/
  
  /// @brief One registration.  ALIBVR_TASK specializes this template.
  // «CPP_SLOT[^  ,]»
  template <typename Here, unsigned N>
  struct _Slot {
    static constexpr bool used = false;
  };
  /*¤*/
  
  /**
   * @brief Executes one task if it is due.
   * 
   * Every Slot has its own `start` and `pause` variables.
   **/
  // «CPP_EXEC[^  ,]»
  template <typename Slot>
  inline void _exec() {
    if constexpr (Slot::used) {
      constexpr auto task = Slot::task;
      static_assert(Task<task>,
                    "A task must be a function `void f(T)` or `T f(T)`, where T is "
                    "uint8_t, uint16_t, uint32_t or uint64_t.");
      typedef _TaskTypes<decltype(+task)> Types;
      typedef typename Types::clock_t clock_t;
      
      const clock_t now = alibvr::clock::now<clock_t>();
      if constexpr (Types::returns_pause) {
        static constinit clock_t start = 0;
        static constinit clock_t pause = 0;
        if (static_cast<clock_t>(now - start) >= pause) {
          start = now;
          pause = task(now);
        }
      } else {
        task(now);
      }
    }
  }
  
  template <typename Here, unsigned... N>
  inline void _exec_all(std::index_sequence<N...>) {
    (_exec<_Slot<Here, N>>(), ...);
  }
  /*¤*/
  
  /*
   * TODO Try to provide the following functionality for the tasks subsystem.
   *     
    // if all tasks are done
    // power down
    // go to sleep without race conditions...
    cli();
    if (isAllTasksStopped()) {
      sleep_enable();
      sei();
      sleep_cpu();
      sleep_disable();
    }
    sei();
   */
}

/**
 * @brief Register a task.
 * 
 * Must be used outside of functions, classes and namespaces.
 * 
 * ```
+++ONE_SEC_TASK[^, * ]+++
 * ```
 * 
 * @param ... The task.  Every function which fulfills the concept
 *   tasks::Task.  Lambdas are possible as well.
 **/
// «CPP_ALIBVR_TASK»
#define ALIBVR_TASK(...) \
  template <> \
  struct alibvr::tasks::_Slot<alibvr::internal::here, __COUNTER__> { \
    static constexpr bool used = true; \
    static constexpr auto task = __VA_ARGS__; \
  }
/*¤*/

/**
 * @brief Executes all tasks, which are due, in the order of their
 * registration.  Usually called in an endless loop in `main`.
 * 
 * Tasks which are registered after this line are not executed.
 * 
 * This has to be a macro, because `__COUNTER__` must be evaluated here.
 **/
// «CPP_EXEC_TASKS»
#define ALIBVR_EXEC_TASKS() \
  alibvr::tasks::_exec_all<alibvr::internal::here>(std::make_index_sequence<__COUNTER__>())
/*¤*/
