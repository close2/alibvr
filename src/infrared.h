#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <util/atomic.h>

#include "clock.h"
#include "irqs.h"
#include "pin_irqs.h"
#include "ports.h"
#include "timers.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <optional>


/**
 * @file
 *
 * @brief Infrared remote controls, which use the NEC protocol.
 *
 * @snippet{trimleft} example_infrared.cpp infrared_ex
 *
 * The receiver is a module like the TSOP38238 or VS1838B, which already removes the
 * 38 kHz carrier.  Its output is low while it receives light:
 *
 * ```
 * ▔▁▁▁▁▁▁▁▁▔▔▔▔▁▔▁▔▔▔▁▔▁▔▔▔
 *  |  9 ms | 4.5|0|  1|0| ...  32 bits
 * ```
 *
 * The time between two falling edges is used to distinguish the bits, because the
 * modules change the length of the pulses.
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief Infrared related code is in this namespace.
 **/
namespace alibvr::infrared {

  /// @brief What is sent if a button is pressed.
  // [infrared_code]
  struct Code {
    /// @brief 8 bits, or 16 bits if the remote control uses extended addresses.
    uint16_t address = 0;
    uint8_t command = 0;
    /// @brief The button is still pressed.  Sent every 108 - 110 ms.
    bool is_repeat = false;

    constexpr bool operator==(const Code&) const = default;
  };
  // [infrared_code]

  /// @brief The settings of the receiver.
  // [infrared_receiver_config]
  struct ReceiverConfig {
    /// @brief Executed in the irq handler for every code.  If it isn't set use read().
    void (*task)(Code) = nullptr;
    /// @brief The receiver module is connected with an additional transistor.
    bool inverted = false;
  };
  // [infrared_receiver_config]

  /// @brief Converts µs to clock units and rounds.
  template <uint32_t us>
  consteval uint16_t _units() {
    constexpr uint64_t units = (us * uint64_t(F_CPU) / 64 + 500000) / 1000000;
    static_assert(units > 0 && units <= 0xFFFF);
    return units;
  }

  /// @brief The 4 bytes of a frame, in the order in which they are sent.  Returns nothing
  /// if there is an error.
  // The first two bytes are either address and inverted address, or an extended address.
  constexpr std::optional<Code> _decode(const uint8_t (&bytes)[4]) {
    if (uint8_t(~bytes[2]) != bytes[3]) return {};
    const bool is_extended = uint8_t(~bytes[0]) != bytes[1];
    return Code{is_extended ? uint16_t(bytes[1] << 8 | bytes[0]) : uint16_t(bytes[0]), bytes[2], false};
  }

  /**
   * @brief Receives the codes of a remote control.  Has only static functions.
   *
   * Must be registered with ALIBVR_INFRARED.
   *
   * @tparam Pin The pin, which is connected with the output of the receiver module.
   * @tparam config The settings.  See ReceiverConfig.
   **/
  template <alibvr::ports::IsPin Pin, ReceiverConfig config = {}>
  class Receiver {
    static_assert(F_CPU >= 1000000, "The receiver needs at least 1 MHz.");
    static constexpr bool has_task = internal::is_set<config.task>;

    static inline constinit bool was_light = false;
    static inline constinit uint16_t light_start = 0;
    static inline constinit uint16_t light_end = 0;
    /// @brief The first pulse with 9 ms has just been received.
    static inline constinit bool is_start = false;
    /// @brief The number of missing bits.  0: waits for the start.
    static inline constinit uint8_t missing = 0;
    static inline constinit uint8_t bytes[4] = {};

    /// @brief The last code.  Repeated if there is a repeat code.
    static inline constinit Code last = {};
    static inline constinit uint32_t last_time = 0;
    static inline constinit bool may_repeat = false;

    /// @brief Not used if there is a task.
    static inline constinit Code unread = {};
    static inline constinit volatile bool has_unread = false;

    template <uint32_t min_us, uint32_t max_us>
    static bool is_between(uint16_t duration) {
      return duration >= _units<min_us>() && duration <= _units<max_us>();
    }

    static void received() {
      last_time = alibvr::clock::now<uint32_t>();
      may_repeat = true;
      if constexpr (has_task) {
        config.task(last);
      } else {
        // Otherwise the program would never see that the button was pressed.
        if (last.is_repeat && has_unread) return;
        unread = last;
        has_unread = true;
      }
    }

    static void received_repeat() {
      // One of them may be lost.
      constexpr uint32_t max = alibvr::clock::ms_to_units<250>();
      if (!may_repeat || alibvr::clock::now<uint32_t>() - last_time > max) {
        may_repeat = false;  // We don't know the button.
        return;
      }
      last.is_repeat = true;
      received();
    }

    static void received_bit(bool bit) {
      uint8_t& byte = bytes[uint8_t(32 - missing) / 8];
      byte = byte >> 1 | (bit ? 0x80 : 0);
      if (--missing != 0) return;
      if (const auto code = _decode(bytes)) {
        last = *code;
        received();
      } else {
        may_repeat = false;
      }
    }

    static void on_change() {
      const bool is_light = bool(Pin::PIN) == config.inverted;
      if (is_light == was_light) return;  // Another pin of the same port has changed.
      was_light = is_light;
      const uint16_t now = alibvr::clock::now<uint16_t>();

      if (!is_light) {
        light_end = now;
        const uint16_t duration = now - light_start;
        is_start = is_between<7200, 10800>(duration);
        // Not even an additional 300 us are a valid bit.
        if (duration > _units<1000>()) missing = 0;
        return;
      }

      if (is_start) {
        is_start = false;
        const uint16_t pause = now - light_end;
        if (is_between<3375, 5400>(pause)) missing = 32;
        else if (is_between<1800, 3374>(pause)) received_repeat();
      } else if (missing != 0) {
        // 0: 1125 us, 1: 2250 us
        const uint16_t period = now - light_start;
        if (is_between<800, 2800>(period)) received_bit(period > _units<1687>());
        else missing = 0;
      }
      light_start = now;
    }

    typedef alibvr::pin_irqs::Change<on_change, Pin> Irq;

  public:
    /// @brief Enables global irqs, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      using alibvr::ports::PullUp;
      // The modules have their own pull up, but this one keeps the pin quiet without module.
      Pin::setToInput(config.inverted ? PullUp::Off : PullUp::On);
      Irq::enable();
    }

    static void turn_off() { Irq::disable(); }

    /**
     * @brief Returns the last code, or nothing if there is no new one.
     *
     * Only one code is stored.  Call it at least every 100 ms.  If a repeat code follows
     * before the first code was read, only the first one is returned.
     **/
    [[nodiscard]] static std::optional<Code> read() requires (!has_task) {
      if (!has_unread) return {};
      Code code;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        code = unread;
        has_unread = false;
      }
      return code;
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = Irq::irqs;

    /// @brief The irq handler, which is registered by ALIBVR_INFRARED.
    static void handle(alibvr::irqs::Irq) { on_change(); }
  };


  /// @brief The settings of the sender.
  struct SenderConfig {
    /// @brief The frequency of the carrier in Hz.
    uint32_t frequency = 38000;
  };

  /**
   * @brief Behaves like a remote control.  Has only static functions.
   *
   * The led must be connected with PIN_OC2B (3), and is on if the pin is high.  Timer2
   * creates the carrier, and can't be used for anything else.
   *
   * The functions wait until everything has been sent.  Don't use them in irq handlers.
   *
   * @tparam config The settings.  See SenderConfig.
   **/
  template <SenderConfig config = {}>
  class Sender {
    static_assert(config.frequency >= 30000 && config.frequency <= 60000,
                  "The frequency of the carrier must be 30000 - 60000.");

    typedef alibvr::timers::Timer<2, {
      .mode = alibvr::timers::Mode::FastPwm,
      .frequency = config.frequency
    }> Carrier;
    typedef PIN_OC2B Pin;

    /// @brief The time between the start of two codes.
    static constexpr uint32_t period = alibvr::clock::ms_to_units<110>();

    static inline constinit uint32_t last_start = 0;
    static inline constinit bool has_sent = false;

    /// @brief The led is only connected with the running timer while it should be on.
    static void set_light(bool on) {
      if (on) TCCR2A |= _BV(COM2B1);
      else TCCR2A &= ~_BV(COM2B1);
    }

    static void wait_until(uint16_t time) {
      while (static_cast<int16_t>(alibvr::clock::now<uint16_t>() - time) < 0);
    }

    /// @brief Returns the end.
    template <uint32_t light_us, uint32_t pause_us>
    static uint16_t pulse(uint16_t start) {
      set_light(true);
      const uint16_t end = start + _units<light_us>();
      wait_until(end);
      set_light(false);
      const uint16_t next = start + _units<light_us + pause_us>();
      wait_until(next);
      return next;
    }

    /// @brief Waits until 110 ms after the start of the last code, and returns the start of
    /// the new one.
    static uint16_t start() {
      while (has_sent && alibvr::clock::now<uint32_t>() - last_start < period);
      has_sent = true;
      // The next tick, otherwise the first pulse would be shorter.
      const uint32_t now = alibvr::clock::now<uint32_t>() + 1;
      last_start = now;
      wait_until(now);
      return now;
    }

  public:
    static void init() {
      alibvr::irqs::_reserve_timer<2, alibvr::irqs::_TimerUser::Infrared>();
      Pin::PORT = 0;
      Pin::DDR = alibvr::ports::DataDirection::Output;
      // A third is enough: receivers only see the carrier, and the led may be brighter.
      Carrier::B::set((uint16_t(Carrier::top) + 1) / 3 - 1);
      Carrier::_init();
    }

    static void turn_off() {
      set_light(false);
      Carrier::stop();
    }

    /**
     * @brief Sends a code.  Needs up to 80 ms.
     *
     * If the last code has started less than 110 ms ago, it first waits.  Addresses above
     * 255 are sent as extended address.
     **/
    static void send(uint16_t address, uint8_t command) {
      const uint8_t low = address;
      const uint8_t high = address > 0xFF ? address >> 8 : ~low;
      const uint8_t bytes[] = {low, high, command, uint8_t(~command)};

      uint16_t time = pulse<9000, 4500>(start());
      for (uint8_t byte : bytes) {
        for (uint8_t i = 0; i < 8; i++) {
          time = byte & 1 ? pulse<563, 1687>(time) : pulse<563, 562>(time);
          byte >>= 1;
        }
      }
      pulse<563, 100>(time);
    }

    /// @brief The button is still pressed.  Needs 12 ms, but first waits until 110 ms after
    /// the start of the last code: call it as often as you like directly after send().
    static void send_repeat() {
      pulse<563, 100>(pulse<9000, 2250>(start()));
    }
  };
}

/**
 * @brief Registers the irq handler of an infrared::Receiver.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The Receiver.  Usually the name of a `typedef`.
 **/
#define ALIBVR_INFRARED(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)

#pragma pop_macro("F_CPU")
