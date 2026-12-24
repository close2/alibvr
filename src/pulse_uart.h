#pragma once

#include <stdint.h>
#include <avr/io.h>

#include "buffer.h"
#include "clock.h"
#include "irqs.h"
#include "pin_irqs.h"
#include "ports.h"
#include "text.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"

#include <optional>


/**
 * @file
 *
 * @brief Sends bytes with pulses of different length.  For cheap 433 MHz
 * transmitters and receivers.
 *
 * @snippet{trimleft} example_pulse_uart.cpp pulse_uart_ex
 *
 * A normal uart doesn't work with those modules: they only transmit changes, and
 * distort the length of pulses.  Here only the time between two rising edges is
 * important:
 *
 * ```
 *  ▔▔▁▁▁▁▁▔▁▔▁▁▔▁▔
 *    |sync |0|1 |0|
 * ```
 *
 * - 0: `zero_us`
 * - 1: 1.5 * `zero_us`
 * - Start of a byte (sync): 3 * `zero_us`
 *
 * The least significant bit is sent first.  A byte needs 11 - 15 * `zero_us`.
 *
 * Inspired by http://www.romanblack.com/RF/cheapRFmodules.htm
 **/


/**
 * @brief Pulse uart related code is in this namespace.
 **/
namespace alibvr::pulse_uart {

  /// @brief The settings of the transmitter.
  // [pulse_uart_tx_config]
  struct TxConfig {
    /// @brief The duration of a 0.  Must be the same for both sides.
    uint16_t zero_us = 1000;
    /// @brief The output is low while nothing is sent.
    bool inverted = false;
  };
  // [pulse_uart_tx_config]

  /// @brief The settings of the receiver.  Needs either rx_buffer or rx_task.
  // [pulse_uart_rx_config]
  struct RxConfig {
    uint16_t zero_us = 1000;
    bool inverted = false;

    /// @brief The number of received bytes which can wait for read() (0 - 255).
    uint8_t rx_buffer = 0;
    /// @brief Executed in the irq handler for every received byte.
    void (*rx_task)(uint8_t) = nullptr;
  };
  // [pulse_uart_rx_config]

  /// @brief zero_us in units of the clock.
  template <uint16_t zero_us>
  consteval uint16_t _zero_units() {
    constexpr uint32_t units = alibvr::clock::us_to_units<zero_us>();
    static_assert(units >= 8, "zero_us is too short for the resolution of the clock (64 / F_CPU).");
    static_assert(units < 0x2000, "zero_us is too long.");
    return units;
  }

  /**
   * @brief The transmitter.  Has only static functions.
   *
   * Waits until everything has been sent.  Never returns if irqs are disabled, because the
   * clock then stands still.
   *
   * @tparam Pin The output.
   * @tparam config The settings.  See TxConfig.
   **/
  template <alibvr::ports::IsPin Pin, TxConfig config = {}>
  class Tx {
    static constexpr uint16_t zero = _zero_units<config.zero_us>();
    /// @brief The output is always high for the same time.
    static constexpr uint16_t high = zero / 2;

    static void wait_until(uint16_t time) {
      while (static_cast<int16_t>(alibvr::clock::now<uint16_t>() - time) < 0);
    }

    /// @brief Sends one rising edge.  Returns when it has finished.
    static uint16_t pulse(uint16_t start, uint16_t duration) {
      Pin::PORT = config.inverted;
      wait_until(start + duration - high);
      Pin::PORT = !config.inverted;
      wait_until(start + duration);
      return start + duration;
    }

    static void put(char c) { write(static_cast<uint8_t>(c)); }

  public:
    static void init() {
      Pin::PORT = !config.inverted;
      Pin::DDR = alibvr::ports::DataDirection::Output;
    }

    static void write(uint8_t c) {
      uint16_t time = alibvr::clock::now<uint16_t>();
      time = pulse(time, 3 * zero);
      for (uint8_t i = 0; i < 8; i++) {
        time = pulse(time, c & 1 ? zero + zero / 2 : zero);
        c >>= 1;
      }
    }

    /// @brief Sends text.  See uart::Uart::print().
    static void print(auto... values) {
      (alibvr::text::print<put>(values), ...);
    }
  };

  /**
   * @brief The receiver.  Has only static functions.
   *
   * Must be registered with ALIBVR_PULSE_UART.
   *
   * Without a signal cheap receivers create noise.  Some of it looks like valid
   * bytes: always send something which allows you to detect errors.
   *
   * @tparam Pin The input.
   * @tparam config The settings.  See RxConfig.
   **/
  template <alibvr::ports::IsPin Pin, RxConfig config>
  class Rx {
    static constexpr uint16_t zero = _zero_units<config.zero_us>();
    static constexpr bool has_task = internal::is_set<config.rx_task>;
    static_assert(has_task || config.rx_buffer > 0, "The receiver needs an rx_buffer or an rx_task.");

    typedef Static_Buffer<config.rx_buffer, Rx> rx_buffer;

    static inline constinit bool was_high = true;
    /// @brief 16 bits aren't enough:  there might be a long pause between two bytes.
    static inline constinit uint32_t last_edge = 0;
    static inline constinit uint8_t byte = 0;
    /// @brief The number of missing bits.  0: waits for the start of a byte.
    static inline constinit uint8_t missing = 0;

    static void on_change() {
      const bool is_high = bool(Pin::PIN) != config.inverted;
      const bool is_rising = is_high && !was_high;
      was_high = is_high;
      // Falling edges, and changes of other pins on the same port
      if (!is_rising) return;
      const uint32_t now = alibvr::clock::now<uint32_t>();
      const uint32_t duration = now - last_edge;
      last_edge = now;

      if (duration >= 2 * zero + zero / 4) {  // sync
        missing = 8;
      } else if (duration < zero / 2) {  // noise
        missing = 0;
      } else if (missing != 0) {
        byte = byte >> 1 | (duration >= zero + zero / 4 ? 0x80 : 0);
        if (--missing == 0) {
          if constexpr (has_task) config.rx_task(byte);
          if constexpr (config.rx_buffer > 0) rx_buffer::push(byte);
        }
      }
    }

    typedef alibvr::pin_irqs::Change<on_change, Pin> Irq;

  public:
    /// @brief Enables global irqs, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      Pin::setToInput(alibvr::ports::PullUp::Off);
      Irq::enable();
    }

    static void turn_off() { Irq::disable(); }

    /// @brief Returns the next byte, or nothing if no byte has been received.
    [[nodiscard]] static std::optional<uint8_t> read() requires (config.rx_buffer > 0) {
      if (rx_buffer::is_empty()) return {};
      return rx_buffer::pop();
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = Irq::irqs;

    /// @brief The irq handler, which is registered by ALIBVR_PULSE_UART.
    static void handle(alibvr::irqs::Irq) { on_change(); }
  };
}

/**
 * @brief Registers the irq handler of a pulse_uart::Rx.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The receiver.  Usually the name of a `typedef`.
 **/
#define ALIBVR_PULSE_UART(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
