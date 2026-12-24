#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#include "buffer.h"
#include "irqs.h"
#include "ports.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <optional>
#include <span>


/**
 * @file
 *
 * @brief SPI (serial peripheral interface) as master and as slave.
 *
 * @snippet{trimleft} example_spi.cpp spi_ex
 *
 * The master waits until a byte has been transferred.  Doing this in an irq
 * handler isn't faster: with the fastest settings a byte only needs 16 cycles,
 * an irq handler at least 30.
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief SPI related code is in this namespace.
 **/
namespace alibvr::spi {

  /// @brief The settings of a device, which is connected to the avr.
  // [spi_config]
  struct Config {
    /// @brief In Hz.  The fastest possible frequency, which isn't higher, is
    /// used: F_CPU / 2, / 4,... / 128.
    uint32_t max_frequency = 1000000;

    /// @brief 0 - 3.  See the datasheet of the device.
    /// - 0: The clock is low if idle, and data is read when it rises.
    /// - 1: The clock is low if idle, and data is read when it falls.
    /// - 2: The clock is high if idle, and data is read when it falls.
    /// - 3: The clock is high if idle, and data is read when it rises.
    uint8_t mode = 0;

    bool lsb_first = false;
  };
  // [spi_config]

  /// @brief The part of SPCR, which is the same for master and slave.
  consteval uint8_t _spcr(uint8_t mode, bool lsb_first) {
    return _BV(SPE) | mode << CPHA | (lsb_first ? _BV(DORD) : 0);
  }
  static_assert(CPOL == CPHA + 1);

  struct _Clock {
    uint8_t select;  // SPR1 and SPR0
    bool double_speed;
    uint8_t divisor;  // 0: impossible
  };

  consteval _Clock _clock(uint32_t max_frequency) {
    constexpr _Clock clocks[] = {
      {0, true, 2}, {0, false, 4}, {1, true, 8}, {1, false, 16}, {2, true, 32}, {2, false, 64},
      {3, false, 128}};
    for (const _Clock c : clocks) {
      if (F_CPU <= uint64_t(max_frequency) * c.divisor) return c;
    }
    return {};
  }

  /**
   * @brief A device, which is connected to the avr.  Has only static functions.
   *
   * Every device needs its own pin (slave select).  MOSI, MISO and SCK are
   * shared, and every device may use different settings.
   *
   * @tparam SelectPin The pin, which is connected to the slave select (SS,
   * CS, CE,...) of the device.
   * @tparam config The settings.  See Config.
   **/
  template <alibvr::ports::IsPin SelectPin, Config config = {}>
  class Device {
    static constexpr _Clock clock = _clock(config.max_frequency);
    static_assert(clock.divisor != 0, "The slowest possible frequency is F_CPU / 128.");
    static_assert(config.mode <= 3, "mode must be 0 - 3.");

  public:
    /// @brief The real frequency in Hz.
    static constexpr uint32_t frequency = F_CPU / clock.divisor;

    /**
     * @brief The device is selected as long as this object exists.
     *
     * Returned by select().
     **/
    // [cpp_selection]
    class Selection {
      friend class Device;
      Selection() { SelectPin::PORT = 0; }

    public:
      ~Selection() { SelectPin::PORT = 1; }
      Selection(const Selection&) = delete;
      Selection& operator=(const Selection&) = delete;
    // [cpp_selection]

      /// @brief Sends a byte and returns the one, which is received at the
      /// same time.
      static uint8_t transfer(uint8_t c = 0xFF) {
        SPDR = c;
        while (!(SPSR & _BV(SPIF)));
        return SPDR;
      }

      /// @brief Sends all bytes, and ignores those which are received.
      static void write(std::span<const uint8_t> bytes) {
        for (const uint8_t c : bytes) transfer(c);
      }

      /// @brief Receives bytes, and sends 0xFF.
      static void read(std::span<uint8_t> bytes) {
        for (uint8_t& c : bytes) c = transfer();
      }
    };

    /**
     * @brief Configures the pins.
     *
     * If there is more than one device, initialize all of them before you use
     * the first one.  Otherwise the others might think they are selected.
     *
     * PIN_SS (B2) always becomes an output, even if it is not used:  as an
     * input it would switch the avr to slave mode if it was low.
     **/
    static void init() {
      using alibvr::ports::DataDirection;
      PRR &= ~_BV(PRSPI);  // disable Power Reduction
      SelectPin::PORT = 1;
      SelectPin::DDR = DataDirection::Output;
      PIN_SS::DDR = DataDirection::Output;
      PIN_MOSI::DDR = DataDirection::Output;
      PIN_SCK::DDR = DataDirection::Output;
    }

    /**
     * @brief Selects the device, until the returned object is destroyed.
     *
     * Never select two devices at the same time.
     **/
    [[nodiscard]] static Selection select() {
      // The clock must already be correct when the device is selected.
      SPCR = _spcr(config.mode, config.lsb_first) | _BV(MSTR) | clock.select << SPR0;
      SPSR = clock.double_speed ? _BV(SPI2X) : 0;
      return {};
    }
  };


  /// @brief The settings of a Slave.  Use either on_byte or the buffers.
  // [spi_slave_config]
  struct SlaveConfig {
    uint8_t mode = 0;
    bool lsb_first = false;

    /// @brief Executed in the irq handler for every received byte.  The
    /// result is sent when the master transfers the _next_ byte.
    uint8_t (*on_byte)(uint8_t) = nullptr;

    /// @brief The number of bytes which can wait for write() and read().
    uint8_t tx_buffer = 0;
    uint8_t rx_buffer = 0;
    /// @brief Sent if there is nothing else to send.
    uint8_t idle = 0xFF;
  };
  // [spi_slave_config]

  /**
   * @brief The avr is controlled by another master.  Has only static functions.
   *
   * Must be registered with ALIBVR_SPI_SLAVE.
   *
   * The master must not be faster than a quarter of F_CPU, and it has to wait
   * between two bytes, until the irq handler has stored the next one (about
   * 100 cycles, longer if your program disables irqs).
   *
   * @tparam config The settings.  See SlaveConfig.
   **/
  template <SlaveConfig config>
  class Slave {
    static constexpr bool has_task = internal::is_set<config.on_byte>;
    static_assert(config.mode <= 3, "mode must be 0 - 3.");
    static_assert(has_task != (config.tx_buffer > 0 || config.rx_buffer > 0),
                  "A slave needs either on_byte or at least one buffer.");

    struct Tx;
    struct Rx;
    typedef Static_Buffer<config.tx_buffer, Tx> tx_buffer;
    typedef Static_Buffer<config.rx_buffer, Rx> rx_buffer;

  public:
    /// @brief Configures the pins and enables global irqs, unless
    /// `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      using alibvr::ports::DataDirection;
      using alibvr::ports::PullUp;
      PRR &= ~_BV(PRSPI);  // disable Power Reduction
      PIN_SS::setToInput(PullUp::On);  // not selected if it isn't connected
      PIN_MOSI::DDR = DataDirection::Input;
      PIN_SCK::DDR = DataDirection::Input;
      PIN_MISO::DDR = DataDirection::Output;  // only while selected

      SPCR = _spcr(config.mode, config.lsb_first) | _BV(SPIE);
      SPDR = config.idle;
      alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_SPI_STC>();
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        sei();
#     endif
    }

    static void turn_off() {
      SPCR = 0;
      PIN_MISO::DDR = alibvr::ports::DataDirection::Input;
    }

    /// @brief Does the master currently select us?
    [[nodiscard]] static bool is_selected() { return !PIN_SS::PIN; }

    /// @brief Stores a byte, which is sent as soon as possible.  Returns
    /// false if the buffer is full.
    static bool write(uint8_t c) requires (config.tx_buffer > 0) { return tx_buffer::push(c); }

    /// @brief Returns the next byte, or nothing if no byte has been received.
    [[nodiscard]] static std::optional<uint8_t> read() requires (config.rx_buffer > 0) {
      if (rx_buffer::is_empty()) return {};
      return rx_buffer::pop();
    }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs =
      alibvr::irqs::Irqs().add(alibvr::irqs::Irq::IRQ_SPI_STC);

    /// @brief The irq handler, which is registered by ALIBVR_SPI_SLAVE.
    static void handle(alibvr::irqs::Irq) {
      const uint8_t c = SPDR;
      if constexpr (has_task) {
        SPDR = config.on_byte(c);
      } else {
        SPDR = tx_buffer::is_empty() ? config.idle : tx_buffer::pop();
        // If the buffer is full the byte is lost.
        rx_buffer::push(c);
      }
    }
  };
}

/**
 * @brief Registers the irq handler of a spi::Slave.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The Slave.  Usually the name of a `typedef`.
 **/
#define ALIBVR_SPI_SLAVE(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)

#pragma pop_macro("F_CPU")
