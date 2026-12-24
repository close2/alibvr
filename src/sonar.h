#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <util/atomic.h>

#include "clock.h"
#include "irqs.h"
#include "pin_irqs.h"
#include "ports.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <optional>


/**
 * @file
 *
 * @brief Measures distances with ultrasound (HC-SR04).
 *
 * @snippet{trimleft} example_sonar.cpp sonar_ex
 *
 * After a pulse on the trigger pin, the module sends a short sound.  The echo pin is
 * then high until the sound comes back.  An irq handler measures the time: the program
 * doesn't have to wait.
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief Distance sensor related code is in this namespace.
 **/
namespace alibvr::sonar {

  using alibvr::ports::AnyPin;

  /// @brief The settings of a module.
  // [sonar_config]
  struct Config {
    AnyPin trigger;
    AnyPin echo;

    /// @brief In mm.  Everything farther away is ignored.
    uint16_t max_distance = 4000;
    /// @brief The time between two measurements.  Otherwise the module might hear the
    /// echo of the previous one.
    uint16_t pause_ms = 60;
    /// @brief In m/s.  343 at 20 °C, 331 at 0 °C.
    uint16_t speed_of_sound = 343;
  };
  // [sonar_config]

  // [sonar_status]
  enum class Status : uint8_t {
    /// @brief Nothing has been measured yet.
    Idle,
    /// @brief The module was started, but hasn't answered yet.
    Waiting,
    /// @brief The sound is on its way.
    Measuring,
    /// @brief read() returns the distance.
    Ok,
    /// @brief Nothing is close enough, or the module hasn't answered.
    NoEcho
  };
  // [sonar_status]

  /**
   * @brief A distance sensor.  Has only static functions.
   *
   * Must be registered with ALIBVR_SONAR.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config>
  class Sonar {
    static_assert(config.trigger.bit >= 0 && config.echo.bit >= 0, "Set the pins .trigger and .echo.");
    static_assert(config.max_distance > 0 && config.speed_of_sound > 0);

    typedef alibvr::ports::PinOf<config.trigger> Trigger;
    typedef alibvr::ports::PinOf<config.echo> Echo;
    static_assert(!std::is_same_v<Trigger, Echo>, ".trigger and .echo must be different pins.");

    static constexpr uint32_t max_us = config.max_distance * uint32_t(2000) / config.speed_of_sound;
    /// @brief The module needs a short time until it starts.
    static constexpr uint32_t timeout_us = max_us + 10000;
    static_assert(config.pause_ms * uint32_t(1000) > timeout_us,
                  "The sound needs more time for this distance.  Use a longer pause_ms.");

    static constexpr uint32_t max_units = alibvr::clock::us_to_units<max_us>() + 1;
    static_assert(max_units <= 0xFFFF, "max_distance is too long.");

    static inline constinit volatile Status state = Status::Idle;
    static inline constinit uint32_t start_time = 0;
    static inline constinit bool was_high = false;
    /// @brief While measuring the start, afterwards the duration.
    static inline constinit volatile uint16_t echo = 0;

    static void on_change() {
      const bool is_high = Echo::PIN;
      if (is_high == was_high) return;  // Another pin on the same port
      was_high = is_high;
      const uint16_t now = alibvr::clock::now<uint16_t>();
      if (is_high && state == Status::Waiting) {
        echo = now;
        state = Status::Measuring;
      } else if (!is_high && state == Status::Measuring) {
        echo = now - echo;
        state = echo <= max_units ? Status::Ok : Status::NoEcho;
      }
    }

    typedef alibvr::pin_irqs::Change<on_change, Echo> Irq;

    static constexpr uint16_t to_mm(uint16_t units) {
      // s * (m / s) * 1000 is the way in mm.  The distance is half of it.
      return alibvr::clock::_scale<
        static_cast<uint16_t>(alibvr::internal::clock_prescale::Prescale) * uint64_t(500) *
        config.speed_of_sound, F_CPU>(units);
    }

    static bool is_older_than(uint32_t units) {
      return alibvr::clock::duration_passed(start_time, units);
    }

  public:
    /// @brief The smallest difference which can be measured, in mm (rounded up).
    static constexpr uint16_t resolution = to_mm(1) + 1;

    /// @brief Enables global irqs, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      Trigger::PORT = 0;
      Trigger::DDR = alibvr::ports::DataDirection::Output;
      // Without a module the pin must not change randomly.
      Echo::setToInput(alibvr::ports::PullUp::On);
      was_high = false;
      state = Status::Idle;
      Irq::enable();
    }

    static void turn_off() {
      Irq::disable();
      state = Status::Idle;
    }

    /**
     * @brief Starts a measurement.  Needs 12 µs.
     *
     * Does nothing and returns false, if the pause isn't over, or if the echo pin is
     * still high (some modules wait up to 200 ms for an echo).
     **/
    static bool start() {
      if (state != Status::Idle &&
          !is_older_than(alibvr::clock::ms_to_units<config.pause_ms>())) return false;
      if (Echo::PIN) return false;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        was_high = false;
        state = Status::Waiting;
      }
      start_time = alibvr::clock::now<uint32_t>();
      Trigger::PORT = 1;
      __builtin_avr_delay_cycles((F_CPU + 83333) / 83334);  // 12 us
      Trigger::PORT = 0;
      return true;
    }

    /// @brief Never stays Status::Waiting or Status::Measuring for a long time.
    [[nodiscard]] static Status status() {
      if (!is_running(state) || !is_older_than(alibvr::clock::us_to_units<timeout_us>())) return state;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (is_running(state)) state = Status::NoEcho;
      }
      return state;
    }

    /// @brief Is there a result, or an error?
    [[nodiscard]] static bool is_finished() { return !is_running(status()); }

    /// @brief The distance in mm.  Nothing if there is no echo, or while the module is
    /// measuring.
    [[nodiscard]] static std::optional<uint16_t> read() {
      if (status() != Status::Ok) return {};
      return to_mm(echo);  // Not changed by the irq handler until the next start()
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = Irq::irqs;

    /// @brief The irq handler, which is registered by ALIBVR_SONAR.
    static void handle(alibvr::irqs::Irq) { on_change(); }

  private:
    static constexpr bool is_running(Status s) {
      return s == Status::Waiting || s == Status::Measuring;
    }
  };
}

/**
 * @brief Registers the irq handler of a sonar::Sonar.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The Sonar.  Usually the name of a `typedef`.
 **/
#define ALIBVR_SONAR(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)

#pragma pop_macro("F_CPU")
