#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#include "irqs.h"
#include "ports.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"
#include "internal/power_reduction.h"

#include <array>
#include <optional>
#include <span>


/**
 * @file
 *
 * @brief TWI (two wire interface), which is better known as I2C.
 *
 * @snippet{trimleft} example_twi.cpp twi_ex
 *
 * The master functions wait until everything has been transferred.  They never
 * wait forever.
 *
 * Bus with more than one master aren't supported.
 **/


/**
 * @brief TWI / I2C related code is in this namespace.
 **/
namespace alibvr::twi {

  // [twi_result]
  enum class [[nodiscard]] Result : uint8_t {
    Ok,
    /// @brief Nobody has responded to the address.
    NoDevice,
    /// @brief The device didn't accept all bytes.
    Nack,
    /// @brief There is a short circuit, or another master.
    BusError,
    /// @brief A device blocks the bus, or the pull up resistors are missing.
    Timeout
  };
  // [twi_result]

  /// @brief The settings of the bus.
  // [twi_config]
  struct Config {
    /// @brief In Hz.  Usually 100000 or 400000.  The real frequency is never
    /// higher.
    uint32_t frequency = 100000;

    /// @brief The internal pull ups are too weak (20 - 50 kOhm) for long cables.
    /// Disable them, if the devices only accept 3.3V.
    bool internal_pull_up = true;

    /// @brief How long to wait for a single byte.  Devices are allowed to slow
    /// down the master.
    uint16_t timeout_us = 5000;
  };
  // [twi_config]

  struct _BitRate {
    uint8_t twbr;
    uint8_t prescale;  // The bits TWPS1 and TWPS0
    bool is_possible;
  };

  /// @brief The frequency is F_CPU / (16 + 2 * TWBR * 4^TWPS)
  consteval _BitRate _bit_rate(uint32_t frequency) {
    if (frequency == 0 || F_CPU / 16 < frequency) return {0, 0, false};
    const uint32_t cycles = (F_CPU + frequency - 1) / frequency - 16;
    uint32_t divisor = 2;
    for (uint8_t prescale = 0; prescale < 4; prescale++, divisor *= 4) {
      const uint32_t twbr = (cycles + divisor - 1) / divisor;
      if (twbr <= 255) return {uint8_t(twbr), prescale, true};
    }
    return {0, 0, false};
  }

  /**
   * @brief The avr is the master of the bus.  Has only static functions.
   *
   * Addresses always have 7 bits.  (Some datasheets include the read / write
   * bit: 0xA0 is the address 0x50.)  For higher values the result is NoDevice.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config = {}>
  class Master {
    static constexpr _BitRate bit_rate = _bit_rate(config.frequency);
    static_assert(bit_rate.is_possible,
                  "This frequency isn't possible.  The highest one is F_CPU / 16.");
    static_assert(config.timeout_us * uint64_t(config.frequency) >= 18000000,
                  "timeout_us is too short.  One byte needs 9 / frequency, and devices may be slow.");

    // The values of TWSR
    static constexpr uint8_t started = 0x08;
    static constexpr uint8_t started_again = 0x10;
    static constexpr uint8_t write_address_ack = 0x18;
    static constexpr uint8_t write_address_nack = 0x20;
    static constexpr uint8_t write_ack = 0x28;
    static constexpr uint8_t write_nack = 0x30;
    static constexpr uint8_t read_address_ack = 0x40;
    static constexpr uint8_t read_address_nack = 0x48;
    static constexpr uint8_t read_ack = 0x50;
    static constexpr uint8_t read_nack = 0x58;

    /// @brief Waits until the bits in TWCR have the value.
    static bool wait(uint8_t mask, uint8_t value) {
      for (uint16_t i = config.timeout_us; (TWCR & mask) != value; i--) {
        if (i == 0) return false;
        __builtin_avr_delay_cycles(F_CPU / 1000000);
      }
      return true;
    }

    /// @brief Starts the next step, waits and compares the status.
    static Result execute(uint8_t control, uint8_t expected) {
      TWCR = control | _BV(TWINT) | _BV(TWEN);  // 1 clears TWINT
      if (!wait(_BV(TWINT), _BV(TWINT))) return Result::Timeout;
      const uint8_t status = TWSR & 0xF8;
      if (status == expected) return Result::Ok;
      if (status == write_address_nack || status == read_address_nack) return Result::NoDevice;
      if (status == write_nack) return Result::Nack;
      return Result::BusError;
    }

    static Result start(uint8_t address_and_direction, uint8_t expected) {
      Result result = execute(_BV(TWSTA), started);
      // If the bus was already used by us, this is a "repeated start".
      if (result == Result::BusError && (TWSR & 0xF8) == started_again) result = Result::Ok;
      if (result != Result::Ok) return result;
      TWDR = address_and_direction;
      return execute(0, expected);
    }

    static Result send(uint8_t address, std::span<const uint8_t> bytes) {
      Result result = start(address << 1, write_address_ack);
      for (const uint8_t c : bytes) {
        if (result != Result::Ok) break;
        TWDR = c;
        result = execute(0, write_ack);
      }
      return result;
    }

    static Result receive(uint8_t address, std::span<uint8_t> bytes) {
      Result result = start(address << 1 | 1, read_address_ack);
      for (unsigned i = 0; i < bytes.size() && result == Result::Ok; i++) {
        // The last byte must not be acknowledged.  Otherwise the device
        // continues to send.
        const bool is_last = i == bytes.size() - 1;
        result = execute(is_last ? 0 : _BV(TWEA), is_last ? read_nack : read_ack);
        bytes[i] = TWDR;
      }
      return result;
    }

    static Result stop(Result result) {
      if (result != Result::Timeout) {
        TWCR = _BV(TWINT) | _BV(TWSTO) | _BV(TWEN);
        if (wait(_BV(TWSTO), 0)) return result;
      }
      recover();
      return Result::Timeout;
    }

  public:
    static void init() {
      alibvr::internal::turn_on_power(_BV(PRTWI));
      using alibvr::ports::PullUp;
      const PullUp pull_up = config.internal_pull_up ? PullUp::On : PullUp::Off;
      PIN_SDA::setToInput(pull_up);
      PIN_SCL::setToInput(pull_up);
      TWBR = bit_rate.twbr;
      TWSR = bit_rate.prescale;
      TWCR = _BV(TWEN);
    }

    static void turn_off() {
      TWCR = 0;
      alibvr::internal::turn_off_power(_BV(PRTWI));
    }

    /// @brief Sends bytes to a device.
    static Result write(uint8_t address, std::span<const uint8_t> bytes) {
      if (address > 0x7F) return Result::NoDevice;
      return stop(send(address, bytes));
    }

    /// @brief Receives bytes from a device.  There must be at least one, because
    /// the device already starts to send the first one.
    static Result read(uint8_t address, std::span<uint8_t> bytes) {
      if (address > 0x7F) return Result::NoDevice;
      return stop(receive(address, bytes));
    }

    /// @brief Sends and then receives bytes, without giving up the bus in
    /// between.  This is how registers are read.
    static Result write_read(uint8_t address, std::span<const uint8_t> tx, std::span<uint8_t> rx) {
      if (address > 0x7F) return Result::NoDevice;
      Result result = send(address, tx);
      if (result == Result::Ok) result = receive(address, rx);
      return stop(result);
    }

    /// @brief Is there a device with this address?
    [[nodiscard]] static bool is_present(uint8_t address) { return write(address, {}) == Result::Ok; }

    /**
     * @brief Frees the bus.  Automatically executed after a timeout.
     *
     * If the avr was restarted while a device was sending a 0, the device still
     * waits for the next clock pulse and blocks the bus.  It stops after at
     * most 9 pulses.
     **/
    static void recover() {
      using alibvr::ports::DataDirection;
      constexpr auto delay = [] { __builtin_avr_delay_cycles(F_CPU / 200000 + 1); };
      constexpr auto low = []<typename Pin>(Pin) {
        Pin::PORT = 0;
        Pin::DDR = DataDirection::Output;
      };
      constexpr auto release = []<typename Pin>(Pin) {
        Pin::DDR = DataDirection::Input;
        Pin::PORT = config.internal_pull_up;
      };
      TWCR = 0;  // We control the pins now
      for (uint8_t i = 0; i < 9 && !PIN_SDA::PIN; i++) {
        low(PIN_SCL());
        delay();
        release(PIN_SCL());
        delay();
      }
      // Stop condition: SDA rises while SCL is high
      low(PIN_SCL());
      low(PIN_SDA());
      delay();
      release(PIN_SCL());
      delay();
      release(PIN_SDA());
      delay();
      TWCR = _BV(TWEN);
    }
  };

  /**
   * @brief A device with numbered registers, which is nearly every sensor.
   *
   * @tparam Bus The Master.
   * @tparam address The address of the device (7 bits).
   * @tparam order The order of the bytes, if a register has more than one.
   **/
  template <typename Bus, uint8_t address, std::endian order = std::endian::big>
  struct Device {
    static_assert(address < 0x80, "Addresses have 7 bits.  Remove the read / write bit.");

    [[nodiscard]] static bool is_present() { return Bus::is_present(address); }

    /// @brief Returns nothing if there was an error.
    template <std::integral T = uint8_t>
    [[nodiscard]] static std::optional<T> read_register(uint8_t number) {
      std::array<uint8_t, sizeof(T)> bytes{};
      if (read_registers(number, bytes) != Result::Ok) return {};
      if constexpr (order == std::endian::big) reverse(bytes);
      return std::bit_cast<T>(bytes);
    }

    /// @brief Reads many registers at once.
    static Result read_registers(uint8_t first, std::span<uint8_t> bytes) {
      return Bus::write_read(address, std::array{first}, bytes);
    }

    template <std::integral T = uint8_t>
    static Result write_register(uint8_t number, std::type_identity_t<T> value) {
      auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(value);
      if constexpr (order == std::endian::big) reverse(bytes);
      std::array<uint8_t, sizeof(T) + 1> message{number};
      for (uint8_t i = 0; i < sizeof(T); i++) message[i + 1] = bytes[i];
      return Bus::write(address, message);
    }

  private:
    template <size_t size>
    static void reverse(std::array<uint8_t, size>& bytes) {
      for (uint8_t i = 0; i < size / 2; i++) std::swap(bytes[i], bytes[size - 1 - i]);
    }
  };


  /// @brief The settings of a Slave.  All functions are executed in the irq
  /// handler.  The master has to wait until they are finished.
  // [twi_slave_config]
  struct SlaveConfig {
    uint8_t address = 0;
    /// @brief Also react if the master sends something to everybody (address 0).
    bool general_call = false;
    bool internal_pull_up = true;

    /// @brief The master wants to send bytes (is_read is false), or to receive
    /// them (is_read is true).
    void (*on_start)(bool is_read) = nullptr;
    /// @brief The master has sent a byte.
    void (*on_receive)(uint8_t) = nullptr;
    /// @brief The master wants to have the next byte.
    uint8_t (*on_request)() = nullptr;
    /// @brief The master has finished.
    void (*on_stop)() = nullptr;
  };
  // [twi_slave_config]

  /**
   * @brief The avr is a device, which is controlled by another master.  Has
   * only static functions.
   *
   * Must be registered with ALIBVR_TWI_SLAVE.
   *
   * @tparam config The settings.  See SlaveConfig.
   **/
  template <SlaveConfig config>
  class Slave {
    static_assert(config.address >= 0x08 && config.address < 0x78,
                  "The address must be 0x08 - 0x77.  All others are reserved.");
    static constexpr uint8_t enabled = _BV(TWEN) | _BV(TWIE) | _BV(TWEA);

    static uint8_t request() {
      if constexpr (internal::is_set<config.on_request>) return config.on_request();
      else return 0xFF;
    }

    static void start(bool is_read) {
      if constexpr (internal::is_set<config.on_start>) config.on_start(is_read);
      else (void) is_read;
    }

  public:
    /// @brief Enables global irqs, unless `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      alibvr::internal::turn_on_power(_BV(PRTWI));
      using alibvr::ports::PullUp;
      const PullUp pull_up = config.internal_pull_up ? PullUp::On : PullUp::Off;
      PIN_SDA::setToInput(pull_up);
      PIN_SCL::setToInput(pull_up);
      TWAR = config.address << 1 | config.general_call;
      TWAMR = 0;
      TWCR = enabled;
      alibvr::irqs::require_irq_task<alibvr::irqs::Irq::IRQ_TWI>();
#     if !defined ALIBVR_NO_GLOBAL_IRQ
        sei();
#     endif
    }

    static void turn_off() { TWCR = 0; }

    /// @brief The irqs which are needed.
    static constexpr alibvr::irqs::Irqs irqs = alibvr::irqs::Irqs().add(alibvr::irqs::Irq::IRQ_TWI);

    /// @brief Reacts to a value of TWSR.  Returns the bits for TWCR.
    static uint8_t _handle_status(uint8_t status) {
      switch (status) {
        case 0x60:  // Our address, the master wants to write
        case 0x70:  // The same for a general call
          start(false);
          break;
        case 0x80:  // A byte was received
        case 0x90:  // The same for a general call
          if constexpr (internal::is_set<config.on_receive>) config.on_receive(TWDR);
          break;
        case 0xA8:  // Our address, the master wants to read
          start(true);
          [[fallthrough]];
        case 0xB8:  // The master wants to have another byte
          TWDR = request();
          break;
        case 0xA0:  // Stop or repeated start
        case 0xC0:  // The master doesn't want to have more bytes
        case 0xC8:
          if constexpr (internal::is_set<config.on_stop>) config.on_stop();
          break;
        case 0x00:  // Illegal start or stop.  This is how to reset the hardware.
          return enabled | _BV(TWSTO);
      }
      return enabled;
    }

    /// @brief The irq handler, which is registered by ALIBVR_TWI_SLAVE.
    static void handle(alibvr::irqs::Irq) {
      // The bus is blocked until TWINT is cleared by writing 1.
      TWCR = _handle_status(TWSR & 0xF8) | _BV(TWINT);
    }
  };
}

/**
 * @brief Registers the irq handler of a twi::Slave.
 *
 * Must be used outside of functions, classes and namespaces.
 *
 * @param ... The Slave.  Usually the name of a `typedef`.
 **/
#define ALIBVR_TWI_SLAVE(...) \
  _ALIBVR_IRQ_TASK(__COUNTER__, __LINE__, __VA_ARGS__::irqs, __VA_ARGS__::handle)
