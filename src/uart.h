#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>

#include "buffer.h"
#include "irqs.h"
#include "ports.h"
#include "text.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"
#include "internal/power_reduction.h"

#include <optional>


/**
 * @file
 *
 * @brief The serial interface (USART0) in asynchronous mode.
 *
 * @snippet{trimleft} example_uart.cpp uart_ex
 *
 * All settings are in a Config, which is a template argument.
 *
 * Without buffers write() waits until the previous byte has been sent, and
 * you must call read() before the next two bytes arrive.
 *
 * With buffers (or an rx_task) the work is done in irq handlers.  In this case
 * the uart must be registered with `ALIBVR_UART(MyUart);` and
 * `ALIBVR_IRQS();` must be added after your main.  Otherwise linking fails.
 **/


/**
 * @brief Uart related code is in this namespace.
 **/
namespace alibvr::uart {

  /// @brief The values are written to UPM0x.
  enum class Parity : uint8_t { None = 0, Even = 2, Odd = 3 };

  enum class Error : uint8_t {
    /// @brief No stop bit.  Probably a wrong baud rate.  The byte is ignored.
    Frame,
    /// @brief The parity bit was wrong.  The byte is ignored.
    Parity,
    /// @brief At least one byte before the current one was lost, because the
    /// program was too slow.
    Overrun,
    /// @brief The byte is ignored, because rx_buffer is full.
    BufferFull
  };

  // [uart_config]
  struct Config {
    uint32_t baud = 9600;

    /// @brief The number of bytes which can wait until they are sent (0 - 255).
    uint8_t tx_buffer = 0;
    /// @brief The number of received bytes which can wait for read() (0 - 255).
    uint8_t rx_buffer = 0;

    uint8_t data_bits = 8;  // 5 - 8
    Parity parity = Parity::None;
    uint8_t stop_bits = 1;  // 1 - 2

    /// @brief Executed in the irq handler for every received byte.
    void (*rx_task)(uint8_t) = nullptr;
    /// @brief Executed for every error.  Without buffer or rx_task it is
    /// called by read().
    void (*error_task)(Error) = nullptr;

    /// @brief Instead of a tx_buffer: returns the next byte, or nothing if
    /// there isn't one.  Executed in the irq handler after start_sending().
    std::optional<uint8_t> (*tx_source)() = nullptr;
    /// @brief Executed with true before the first byte, and with false after the
    /// last stop bit.  Needs a tx_buffer or tx_source.  Made for RS485
    /// transceivers, which can't send and receive at the same time.
    void (*tx_active_task)(bool) = nullptr;

    /// @brief Compiling fails if the baud rate isn't possible with this
    /// precision (in 1/1000).
    ///
    /// Both sides together may only differ by 3 - 4%.  The datasheet recommends that each side
    /// is better than 1.5 - 2%.  The default is higher, because it is common to use 115200 with
    /// 16 MHz (2.1%).  This works if the other side is precise.
    uint16_t max_baud_error = 25;
  };
  // [uart_config]

  struct _BaudRate {
    uint16_t ubrr;
    bool double_speed;
    uint32_t error;  // in 1/1000
  };

  /// @brief Calculates the values with the smallest error.  Double speed is
  /// only used if necessary, because the receiver is less tolerant.
  consteval _BaudRate _baud_rate(uint32_t baud) {
    _BaudRate best{0, false, 0xFFFFFFFF};
    for (const bool double_speed : {false, true}) {
      const uint64_t cycles = (double_speed ? 8 : 16) * uint64_t(baud);
      uint64_t divisor = (F_CPU + cycles / 2) / cycles;
      if (divisor < 1) divisor = 1;
      if (divisor > 4096) divisor = 4096;
      const uint64_t exact = cycles * divisor;  // F_CPU, if there is no error
      const uint64_t difference = exact > F_CPU ? exact - F_CPU : F_CPU - exact;
      const uint32_t error = (difference * 1000 + exact / 2) / exact;
      if (error < best.error) best = {uint16_t(divisor - 1), double_speed, error};
    }
    return best;
  }

  /**
   * @brief The uart.  Has only static functions.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config>
  class Uart {
    static_assert(config.baud > 0 && config.data_bits >= 5 && config.data_bits <= 8 &&
                  config.stop_bits >= 1 && config.stop_bits <= 2,
                  "data_bits must be 5 - 8, stop_bits 1 or 2.");
    static constexpr _BaudRate baud_rate = _baud_rate(config.baud);
    static_assert(baud_rate.error <= config.max_baud_error,
                  "This baud rate isn't possible with this F_CPU.  Choose another one, "
                  "or increase max_baud_error.");

    static constexpr bool has_source = internal::is_set<config.tx_source>;
    static constexpr bool has_active_task = internal::is_set<config.tx_active_task>;
    static constexpr bool tx_irq = config.tx_buffer > 0 || has_source;
    static constexpr bool rx_irq = config.rx_buffer > 0 || internal::is_set<config.rx_task>;

    static_assert(!has_source || config.tx_buffer == 0, "Use either tx_buffer or tx_source.");
    static_assert(!has_active_task || tx_irq, "tx_active_task needs a tx_buffer or a tx_source.");

    struct Tx;
    struct Rx;
    typedef Static_Buffer<config.tx_buffer, Tx> tx_buffer;
    typedef Static_Buffer<config.rx_buffer, Rx> rx_buffer;

    /// @brief TXC0 is only set after something has been sent.
    static inline constinit bool has_sent = false;
    /// @brief The last argument of tx_active_task.
    static inline constinit volatile bool is_active = false;

    static void error(Error e) {
      if constexpr (internal::is_set<config.error_task>) config.error_task(e);
      else (void) e;
    }

    static void send(uint8_t c) {
      // If the byte was already sent when TXC0 is cleared, flush() would wait
      // forever.
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        UDR0 = c;
        // Writing 1 clears TXC0
        UCSR0A = (baud_rate.double_speed ? _BV(U2X0) : 0) | _BV(TXC0);
      }
      has_sent = true;
    }

    // [cpp_optional_uart]
    static std::optional<uint8_t> receive() {
      // The order is important:  reading UDR0 changes UCSR0A.
      const uint8_t status = UCSR0A;
      const uint8_t c = UDR0;
      if (status & _BV(DOR0)) error(Error::Overrun);
      if (status & _BV(FE0)) {
        error(Error::Frame);
        return {};
      }
      if (config.parity != Parity::None && (status & _BV(UPE0))) {
        error(Error::Parity);
        return {};
      }
      return c;
    }
    // [cpp_optional_uart]

    static void send_from_buffer() {
      if constexpr (has_source) {
        if (const auto c = config.tx_source()) send(*c);
        else UCSR0B &= ~_BV(UDRIE0);
      } else {
        if (tx_buffer::is_empty()) UCSR0B &= ~_BV(UDRIE0);
        else send(tx_buffer::pop());
      }
    }

    /// @brief Must be called with disabled irqs.
    static void enable_tx_irq() {
      if constexpr (has_active_task) {
        if (!is_active) {
          is_active = true;
          config.tx_active_task(true);
        }
      }
      UCSR0B |= _BV(UDRIE0);
    }

    /// @brief The last bit of a byte has been sent, and there isn't another one
    /// in the hardware.
    static void finish() {
      // Maybe the irq handler wasn't fast enough, and there is more to send.
      if (UCSR0B & _BV(UDRIE0)) return;
      if (is_active) config.tx_active_task(false);
      is_active = false;
    }

    /// @brief Does the work of the irq handlers, if irqs are disabled.
    static void replace_irq_handlers() {
      if (SREG & _BV(SREG_I)) return;
      if ((UCSR0B & _BV(UDRIE0)) && (UCSR0A & _BV(UDRE0))) send_from_buffer();
    }

    static void put(char c) { write(static_cast<uint8_t>(c)); }

  public:
    /**
     * @brief Starts the receiver and the transmitter.
     *
     * The internal pull up of RXD is enabled, so that nothing is received if it
     * isn't connected.  The one of TXD is only active after turn_off().
     *
     * If irqs are needed global irqs are enabled, unless
     * `ALIBVR_NO_GLOBAL_IRQ` is defined.
     **/
    static void init() {
      alibvr::internal::turn_on_power(_BV(PRUSART0));
      UBRR0 = baud_rate.ubrr;
      UCSR0A = baud_rate.double_speed ? _BV(U2X0) : 0;
      UCSR0C = static_cast<uint8_t>(config.parity) << UPM00 |
               (config.stop_bits - 1) << USBS0 |
               (config.data_bits - 5) << UCSZ00;
      PIN_RXD::PORT = alibvr::ports::PullUp::On;
      PIN_TXD::PORT = alibvr::ports::PullUp::On;
      UCSR0B = _BV(RXEN0) | _BV(TXEN0) | (rx_irq ? _BV(RXCIE0) : 0) |
               (has_active_task ? _BV(TXCIE0) : 0);

      if constexpr (rx_irq) alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_USART_RX>();
      if constexpr (tx_irq) alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_USART_UDRE>();
      if constexpr (has_active_task) alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_USART_TX>();
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        if constexpr (needs_irq) sei();
#     endif
    }

    /// @brief Waits until everything has been sent, and turns the uart off.
    static void turn_off() {
      flush();
      UCSR0B = 0;
      has_sent = false;
      alibvr::internal::turn_off_power(_BV(PRUSART0));
    }

    /// @brief Can write() store a byte without waiting?
    static bool can_write() {
      if constexpr (has_source) return false;
      else if constexpr (tx_irq) return !tx_buffer::is_full();
      else return UCSR0A & _BV(UDRE0);
    }

    /**
     * @brief Sends one byte.  Waits if the buffer is full.
     *
     * Also works if irqs are disabled.  Don't call it inside of an irq
     * handler and in the main program.
     **/
    static void write(uint8_t c) requires (!has_source) {
      if constexpr (has_active_task) {
        for (bool stored = false; !stored; ) {
          // Without irqs nobody else would empty the buffer.
          replace_irq_handlers();
          // Otherwise the irq handler might deactivate the transmitter now.
          ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
            stored = tx_buffer::push(c);
            if (stored) enable_tx_irq();
          }
        }
      } else if constexpr (tx_irq) {
        // Without irqs nobody else would empty the buffer.
        while (!tx_buffer::push(c)) replace_irq_handlers();
        UCSR0B |= _BV(UDRIE0);
      } else {
        while (!can_write());
        send(c);
      }
    }

    /// @brief tx_source has a new byte.
    static void start_sending() requires (has_source) {
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) enable_tx_irq();
    }

    /**
     * @brief Sends text.
     *
     * Every argument is one of: `char`, `"text"`, `"text"_flash`, a number, or
     * `text::Hex(number)`.  uint8_t is a number.  Use write() to send bytes.
     **/
    // [cpp_print]
    static void print(auto... values) requires (!has_source) {
      (alibvr::text::print<put>(values), ...);
    }
    // [cpp_print]

    /**
     * @brief Returns the next byte, or nothing if no byte has been received.
     *
     * Always returns nothing if there is an rx_task but no rx_buffer.
     **/
    [[nodiscard]] static std::optional<uint8_t> read() {
      if constexpr (rx_irq) {
        if (rx_buffer::is_empty()) return {};
        return rx_buffer::pop();
      } else {
        if (!(UCSR0A & _BV(RXC0))) return {};
        return receive();
      }
    }

    /// @brief Waits for the next byte.
    [[nodiscard]] static uint8_t wait_and_read() {
      static_assert(config.rx_buffer > 0 || !rx_irq, "read() needs an rx_buffer if there is an rx_task.");
      for (;;) if (const auto c = read()) return *c;
    }

    /// @brief Waits until everything has been sent, including the last stop bit.
    static void flush() {
      if constexpr (tx_irq) while (UCSR0B & _BV(UDRIE0)) replace_irq_handlers();
      if constexpr (has_active_task) {
        // The flag is cleared by the irq handler, wait for the result.
        while (is_active) {
          if (!(SREG & _BV(SREG_I)) && (UCSR0A & _BV(TXC0))) finish();
        }
      } else {
        if (has_sent) while (!(UCSR0A & _BV(TXC0)));
      }
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = [] {
      alibvr::irqs::Irqs result;
      if (rx_irq) result.add(alibvr::irqs::Irq::IRQ_USART_RX);
      if (tx_irq) result.add(alibvr::irqs::Irq::IRQ_USART_UDRE);
      if (has_active_task) result.add(alibvr::irqs::Irq::IRQ_USART_TX);
      return result;
    }();
    static constexpr bool needs_irq = irqs.bits != 0;

    /// @brief The irq handler, which is registered by ALIBVR_UART.
    static void handle(alibvr::irqs::Irq irq) {
      if constexpr (rx_irq) {
        if (irq == alibvr::irqs::Irq::IRQ_USART_RX) {
          if (const auto c = receive()) {
            if constexpr (internal::is_set<config.rx_task>) config.rx_task(*c);
            if constexpr (config.rx_buffer > 0) {
              if (!rx_buffer::push(*c)) error(Error::BufferFull);
            }
          }
        }
      }
      if constexpr (tx_irq) {
        if (irq == alibvr::irqs::Irq::IRQ_USART_UDRE) send_from_buffer();
      }
      if constexpr (has_active_task) {
        if (irq == alibvr::irqs::Irq::IRQ_USART_TX) finish();
      }
    }
  };
}

/**
 * @brief Registers the irq handlers of a Uart.
 *
 * Must be used outside of functions, classes and namespaces.  Only
 * necessary if there is a buffer or an rx_task.
 *
 * @param ... The Uart.  Usually the name of a `typedef`.
 **/
#define ALIBVR_UART(...) \
  static_assert(__VA_ARGS__::needs_irq, "Without buffers and rx_task there is nothing to register."); \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
