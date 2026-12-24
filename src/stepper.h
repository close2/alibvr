#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>

#include "irqs.h"
#include "ports.h"
#include "timers.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"


/**
 * @file
 *
 * @brief Moves stepper motors in the background, with a limited acceleration.
 *
 * @snippet{trimleft} example_stepper.cpp stepper_ex
 *
 * There are two kinds of motors:
 *
 * - StepDirection: drivers with a step and a direction input (A4988, DRV8825,
 *   TMC2208,...)
 * - FourWires: 4 transistors, for instance the ULN2003 of the small 28BYJ-48.
 *
 * One timer irq controls all of them.  In every period ("tick") the speed is added to a
 * 16 bit number, and the motor makes a step if this number overflows.  Nothing has to be
 * divided, and all motors are independent.
 *
 * Steps are only possible at a tick:  the time between two steps varies by one tick.
 **/


/**
 * @brief Stepper motor related code is in this namespace.
 **/
namespace alibvr::stepper {

  using alibvr::ports::AnyPin;

  /// @brief The settings of Motors.
  // [stepper_config]
  struct Config {
    /// @brief 1 or 2.  The timer can't be used for anything else.
    uint8_t timer = 2;
    /// @brief In Hz.  Motors can't be faster than half of it.  8 MHz: 10000, 16 MHz: 20000.
    uint32_t tick_frequency = F_CPU / 800;
  };
  // [stepper_config]

  /// @brief A motor with a driver, which has a step and a direction input.
  // [stepper_step_direction]
  struct StepDirectionConfig {
    AnyPin step;
    AnyPin direction;
    /// @brief Not necessary.  The motor has power while this pin is low.
    AnyPin enable = {};
    /// @brief The direction pin is low for higher positions.
    bool reverse = false;

    /// @brief In steps per second.
    uint16_t max_speed = 500;
    /// @brief In steps per second².  1000: after 0.5 s the speed is 500.
    uint32_t acceleration = 1000;
    /// @brief Turn off the power after the motor has stopped for this time.  0: never.
    /// It can then be moved by hand.
    uint16_t release_after_ms = 0;

    /// @brief The minimum length of a pulse.  A4988: 1, DRV8825: 2.
    uint8_t pulse_us = 2;
  };
  // [stepper_step_direction]

  /// @brief A motor, which is directly controlled by 4 transistors.
  // [stepper_four_wires]
  struct FourWiresConfig {
    /// @brief In the order in which the coils must be switched on.
    AnyPin in1;
    AnyPin in2;
    AnyPin in3;
    AnyPin in4;
    /// @brief Half steps: twice as many steps, and quieter.  Full steps are stronger.
    bool half_steps = true;
    bool reverse = false;

    /// @brief The same as in StepDirectionConfig.
    uint16_t max_speed = 500;
    uint32_t acceleration = 1000;
    uint16_t release_after_ms = 0;
  };
  // [stepper_four_wires]

  /// @brief The pins of a motor with step and direction input.
  template <StepDirectionConfig config>
  struct _StepDirectionPins {
    static_assert(config.step.bit >= 0 && config.direction.bit >= 0,
                  "Set the pins of the motor: .step and .direction");
    static_assert(config.pulse_us <= 20, "pulse_us is too long for an irq handler.");
    typedef alibvr::ports::PinOf<config.step> StepPin;
    typedef alibvr::ports::PinOf<config.direction> DirectionPin;
    static constexpr bool has_enable = config.enable.bit >= 0;

    static void set_power(bool on) {
      if constexpr (has_enable) alibvr::ports::PinOf<config.enable>::PORT = !on;
      else (void) on;
    }
    static void init() {
      using alibvr::ports::DataDirection;
      StepPin::PORT = 0;
      StepPin::DDR = DataDirection::Output;
      DirectionPin::DDR = DataDirection::Output;
      set_power(false);
      if constexpr (has_enable) alibvr::ports::PinOf<config.enable>::DDR = DataDirection::Output;
    }
    static void set_direction(bool forward) { DirectionPin::PORT = forward != config.reverse; }
    static void step(bool) {
      StepPin::PORT = 1;
      __builtin_avr_delay_cycles((config.pulse_us * uint64_t(F_CPU) + 999999) / 1000000);
      StepPin::PORT = 0;
    }
  };

  // Bit 0 is in1.  Full steps only use every second one, with two coils.
  inline constexpr uint8_t _coils[8] PROGMEM = {
    0b0001, 0b0011, 0b0010, 0b0110, 0b0100, 0b1100, 0b1000, 0b1001};

  template <FourWiresConfig config>
  struct _FourWiresPins {
    static_assert(config.in1.bit >= 0 && config.in2.bit >= 0 && config.in3.bit >= 0 && config.in4.bit >= 0,
                  "Set all pins of the motor: .in1, .in2, .in3 and .in4");

    /// @brief The position in _coils.  Not changed by set_position().
    static inline constinit uint8_t number = 1;

    template <alibvr::ports::IOReg io>
    static void write(uint8_t value) {
      using alibvr::ports::PinOf;
      alibvr::ports::set_pins<io, PinOf<config.in4>, PinOf<config.in3>,
                                  PinOf<config.in2>, PinOf<config.in1>>(value);
    }

    static void set_power(bool on) {
      write<alibvr::ports::IOReg::PORTx>(on ? pgm_read_byte(&_coils[number]) : 0);
    }
    static void init() {
      set_power(false);
      write<alibvr::ports::IOReg::DDRx>(0b1111);
    }
    static void set_direction(bool) {}
    static void step(bool forward) {
      constexpr uint8_t distance = config.half_steps ? 1 : 2;
      number = (forward != config.reverse ? number + distance : number - distance) & 7;
      set_power(true);
    }
  };

  /**
   * @brief Calculates the speed.
   *
   * Units: a distance of 0x10000 is one step.  The speed is the distance per tick.
   * It changes every `period` ticks, and is always a multiple of `change`.
   **/
  struct _Ramp {
    uint16_t period;  // 2^n
    uint16_t change;  // 0: impossible
    uint16_t max;
    bool can_stop;    // The distance, which is needed to stop, isn't too long.
  };

  /// @brief The speed is as precise as possible, the acceleration might be a bit lower.
  consteval _Ramp _ramp(uint32_t tick_frequency, uint16_t max_speed, uint32_t acceleration) {
    const uint64_t max = (uint64_t(max_speed) << 16) / tick_frequency;
    if (max == 0) return {};
    const uint64_t square = uint64_t(tick_frequency) * tick_frequency;
    // Short periods are smoother, but the change must be big enough to be precise.
    for (uint32_t period = 8; period <= 0x4000; period *= 2) {
      const uint64_t change_square = uint64_t(acceleration) * period << 16;  // change * square
      uint64_t count = (max * square + change_square - 1) / change_square;
      const uint64_t change = max / count;
      // The lowest speed must be less than one step per period, otherwise the motor couldn't
      // stop at every position.  Twice the period needs four times this distance.
      const bool may_continue = change * period * 5 < 0x10000 && period < 0x4000;
      if (change < 32 && count > 4 && may_continue) continue;
      if (change == 0 || change * period >= 0x10000) return {};
      count = max / change;  // might be higher, because change was rounded down
      const uint64_t brake = change * period * (count * (count - 1) / 2);
      // The motor only looks at the target once per period.  Until then it continues, and might
      // even become faster.
      const uint64_t distance = brake + 2 * count * change * period + change * period;
      return {uint16_t(period), uint16_t(change), uint16_t(count * change), distance >> 16 < 0x7FFF};
    }
    return {};
  }

  /**
   * @brief Everything which is the same for all kinds of motors.  Only has static
   * functions.
   *
   * Use StepDirection or FourWires.
   *
   * Positions are counted in steps, and start with 0.
   **/
  template <typename Pins, uint16_t max_speed, uint32_t acceleration, uint16_t release_after_ms>
  class Motor {
    static_assert(max_speed > 0 && acceleration > 0, "max_speed and acceleration must not be 0.");

    // Shared with the irq handler
    static inline constinit volatile int32_t current = 0;
    static inline constinit volatile int32_t target = 0;
    static inline constinit volatile bool is_stopping = false;
    static inline constinit volatile uint16_t speed = 0;

    // Only used in the irq handler.  Units: see _Ramp.
    static inline constinit bool forward = true;
    static inline constinit bool has_power = false;
    static inline constinit uint16_t phase = 0;
    static inline constinit uint16_t ticks = 1;  // until the next change of the speed
    static inline constinit uint32_t path = 0;   // the distance until then: speed * period
    static inline constinit uint32_t brake = 0;  // additionally, if the speed is then reduced to 0
    static inline constinit uint16_t idle = 0;

    static void set_power(bool on) {
      has_power = on;
      Pins::set_power(on);
    }

    template <uint32_t tick_frequency, _Ramp ramp>
    static void change_speed() {
      constexpr uint32_t path_change = uint32_t(ramp.change) * ramp.period;
      int32_t remaining = target - current;

      uint16_t v = speed;
      const bool stopping = is_stopping;

      if (v == 0) {
        if (stopping) {
          is_stopping = false;
          target = current;
          return;
        }
        if (remaining == 0) {
          if constexpr (release_after_ms != 0) {
            constexpr uint32_t periods =
              (uint64_t(release_after_ms) * tick_frequency / ramp.period + 999) / 1000;
            static_assert(periods <= 0xFFFF, "release_after_ms is too long.");
            if (has_power && ++idle >= periods) set_power(false);
          }
          return;
        }
        forward = remaining > 0;
        Pins::set_direction(forward);
        if constexpr (release_after_ms != 0) {
          idle = 0;
          if (!has_power) set_power(true);
        }
        phase = 0;
      }
      if (!forward) remaining = -remaining;
      if (stopping) remaining = 0;

      uint32_t distance = 0;  // already too far
      if (remaining > 0x7FFF) distance = 0xFFFFFFFF;
      else if (remaining > 0) distance = (uint32_t(remaining) << 16) - phase;

      // Is it possible to stop in time after the next period?
      const uint32_t necessary = path + brake;
      if (v < ramp.max && necessary + path + path_change <= distance) {
        brake += path;
        path += path_change;
        v += ramp.change;
      } else if (necessary > distance) {
        if (v > ramp.change) {
          v -= ramp.change;
          path -= path_change;
          brake -= path;
        } else if (remaining <= 0) {
          v = 0;
          path = 0;
        }
        // Otherwise continue with the lowest speed until the target is reached.
      }
      speed = v;
    }

  public:
    /// @brief Used by Motors.
    template <uint32_t tick_frequency>
    static void _tick() {
      static_assert(max_speed <= tick_frequency / 2,
                    "max_speed must not be higher than half of the tick_frequency.");
      constexpr _Ramp ramp = _ramp(tick_frequency, max_speed, acceleration);
      static_assert(ramp.max != 0 && ramp.change != 0,
                    "This acceleration (or max_speed) isn't possible with this tick_frequency.");
      static_assert(ramp.can_stop,
                    "The motor needs more than 32767 steps to stop.  Use a higher acceleration.");

      const uint16_t s = speed;
      if (s != 0) {
        const uint16_t previous = phase;
        phase = previous + s;
        if (phase < previous) {
          Pins::step(forward);
          current = forward ? current + 1 : current - 1;
        }
      }
      if (--ticks == 0) {
        ticks = ramp.period;
        change_speed<tick_frequency, ramp>();
      }
    }

    /// @brief Used by Motors.
    static void _init(uint8_t number) {
      Pins::init();
      Pins::set_direction(true);
      speed = 0;
      path = 0;
      brake = 0;
      is_stopping = false;
      target = current;
      // Not all motors change their speed at the same tick.
      ticks = number + 1;
      set_power(release_after_ms == 0);
    }

    /// @brief Used by Motors.
    static void _turn_off() {
      emergency_stop();
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) set_power(false);
    }

    /// @brief Starts to move to this position.  Doesn't wait.
    ///
    /// It is possible to change the position while the motor is moving.
    static void move_to(int32_t position) {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        target = position;
        is_stopping = false;
      }
    }

    /// @brief Moves the target:  `move_by(100); move_by(100);` is 200 steps.
    static void move_by(int32_t steps) {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (is_stopping) target = current;
        target = target + steps;
        is_stopping = false;
      }
    }

    /// @brief Stops as soon as possible, without losing steps.
    static void stop() { is_stopping = true; }

    /// @brief Stops immediately.  If the motor was fast it might continue for some
    /// steps, and the position is wrong.
    static void emergency_stop() {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        speed = 0;
        path = 0;
        brake = 0;
        target = current;
        is_stopping = false;
      }
    }

    [[nodiscard]] static bool is_moving() {
      bool result;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) result = speed != 0 || (target != current && !is_stopping);
      return result;
    }

    /// @brief The current position in steps.
    [[nodiscard]] static int32_t position() {
      int32_t result;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) result = current;
      return result;
    }

    /// @brief Changes the number of the current position.  Doesn't move the motor, and
    /// doesn't change the remaining steps.
    static void set_position(int32_t position) {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        target = target + (position - current);
        current = position;
      }
    }

    /// @brief Turns the power on or off.  init() turns it on, unless release_after_ms is
    /// set.
    static void set_enabled(bool on) requires (release_after_ms == 0) {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) set_power(on);
    }
  };

  /// @brief A motor with a driver for step and direction.  See StepDirectionConfig and
  /// Motor.
  template <StepDirectionConfig config>
  using StepDirection = Motor<_StepDirectionPins<config>, config.max_speed, config.acceleration,
                              config.release_after_ms>;

  /// @brief A motor with 4 transistors.  See FourWiresConfig and Motor.
  template <FourWiresConfig config>
  using FourWires = Motor<_FourWiresPins<config>, config.max_speed, config.acceleration,
                          config.release_after_ms>;

  /**
   * @brief All motors.  Has only static functions.
   *
   * Must be registered with ALIBVR_STEPPER.
   *
   * @tparam config The settings.  See Config.
   * @tparam All The motors.
   **/
  template <Config config, typename... All>
  class Motors {
    static_assert(sizeof...(All) > 0 && sizeof...(All) <= 8, "Add 1 - 8 motors.");
    static_assert(config.timer == 1 || config.timer == 2, "Only Timer1 and Timer2 are possible.");

    static void on_tick() { (All::template _tick<tick_frequency>(), ...); }

    typedef alibvr::timers::Timer<config.timer, {
      .mode = alibvr::timers::Mode::Ctc, .frequency = config.tick_frequency, .task_a = on_tick
    }> Timer;

  public:
    /// @brief The real frequency in Hz.
    static constexpr uint32_t tick_frequency =
      F_CPU / static_cast<uint16_t>(Timer::prescale) / (uint32_t(Timer::top) + 1);

    /// @brief Configures the pins, turns the motors on and starts the timer.
    ///
    /// Enables global irqs, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      alibvr::irqs::_reserve_timer<config.timer, alibvr::irqs::_TimerUser::Stepper>();
      uint8_t number = 0;
      (All::_init(number++), ...);
      Timer::_init();
    }

    /// @brief Stops the timer, and turns the motors off.  They stop immediately.  Call init()
    /// to continue.
    static void turn_off() {
      Timer::stop();
      (All::_turn_off(), ...);
    }

    /// @brief Is at least one motor moving?
    [[nodiscard]] static bool is_moving() { return (All::is_moving() || ...); }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = Timer::irqs;

    /// @brief The irq handler, which is registered by ALIBVR_STEPPER.
    static void handle(alibvr::irqs::Irq) { on_tick(); }
  };
}

/**
 * @brief Registers the irq handler of stepper::Motors.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The Motors.  Usually the name of a `typedef`.
 **/
#define ALIBVR_STEPPER(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
