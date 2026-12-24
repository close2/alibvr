#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <util/atomic.h>

#include "ports.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <optional>
#include <span>


/**
 * @file
 *
 * @brief 1-Wire: a bus for many devices, which only needs a single pin.
 *
 * @snippet{trimleft} ds18b20_examples.cpp onewire_search
 *
 * All functions wait until everything has been transferred.  A byte needs
 * 0.6 ms, a reset 1 ms.  They never wait forever.
 *
 * Irqs are only disabled while the exact time is important:
 * - 12 µs to send a 1 or to receive a bit
 * - 62 µs to send a 0
 * - 70 µs during a reset
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief 1-Wire related code is in this namespace.
 **/
namespace alibvr::onewire {

  // [onewire_result]
  enum class [[nodiscard]] Result : uint8_t {
    Ok,
    /// @brief Nobody has responded.
    NoDevice,
    /// @brief The bus is always low: there is a short circuit, or the pull up
    /// resistor is missing.
    BusError,
    /// @brief Something was received, but it is wrong.
    WrongChecksum
  };
  // [onewire_result]

  /// @brief The settings of the bus.
  // [onewire_config]
  struct Config {
    /// @brief The bus needs a pull up resistor with 4.7 kOhm.  The internal one
    /// (20 - 50 kOhm) is only good enough for one device with a very short cable.
    bool internal_pull_up = false;

    /// @brief At least one device isn't connected to VCC (its VDD pin is connected to
    /// GND).  The avr then switches the pin to VCC while the device needs power.
    bool parasite_power = false;
  };
  // [onewire_config]

  /// @brief The checksum of all 1-Wire devices.  The result is 0, if the last
  /// byte is the checksum of the others.
  constexpr uint8_t crc8(std::span<const uint8_t> bytes) {
    uint8_t crc = 0;
    for (uint8_t c : bytes) {
      crc ^= c;
      for (uint8_t i = 0; i < 8; i++) crc = crc & 1 ? crc >> 1 ^ 0x8C : crc >> 1;
    }
    return crc;
  }

  /// @brief The unique number of a device.
  // [onewire_address]
  struct Address {
    /// @brief The family, 6 bytes serial number, and the checksum.
    uint8_t bytes[8];

    /// @brief The type of the device.  For instance 0x28: DS18B20
    constexpr uint8_t family() const { return bytes[0]; }
    constexpr bool is_valid() const { return family() != 0 && crc8(bytes) == 0; }
    constexpr bool operator==(const Address&) const = default;
  };
  // [onewire_address]

  /**
   * @brief The avr is the master of the bus.  Has only static functions.
   *
   * @tparam Pin Any pin.
   * @tparam config The settings.  See Config.
   **/
  template <alibvr::ports::IsPin Pin, Config config = {}>
  class Bus {
    static_assert(F_CPU >= 1000000, "1-Wire needs at least 1 MHz.");

    static constexpr uint32_t cycles(uint32_t us) { return (us * uint64_t(F_CPU) + 999999) / 1000000; }

    template <uint32_t us>
    [[gnu::always_inline]] static void wait() { __builtin_avr_delay_cycles(cycles(us)); }

    /// @brief Changes one bit of a register.  `Pin::DDR = 1;` is the same, but gcc
    /// sometimes calls a function: at 1 MHz this would be too slow.
    template <alibvr::ports::IOReg io, bool value>
    [[gnu::always_inline]] static void set() {
      if constexpr (value) alibvr::ports::_reg<Pin::port, io>() |= _BV(Pin::bit);
      else alibvr::ports::_reg<Pin::port, io>() &= ~_BV(Pin::bit);
    }

    // The bus must never be connected with VCC if a device could connect it
    // with GND.  The order of the instructions is important.
    // [cpp_using_enum]
    [[gnu::always_inline]] static void pull_down() {
      using enum alibvr::ports::IOReg;
      if constexpr (config.internal_pull_up || config.parasite_power) set<PORTx, false>();
      set<DDRx, true>();
    }
    // [cpp_using_enum]
    [[gnu::always_inline]] static void release() {
      using enum alibvr::ports::IOReg;
      set<DDRx, false>();
      if constexpr (config.internal_pull_up) set<PORTx, true>();
    }

  public:
    static constexpr bool has_parasite_power = config.parasite_power;

    static void init() {
      using alibvr::ports::PullUp;
      Pin::setToInput(config.internal_pull_up ? PullUp::On : PullUp::Off);
    }

    /// @brief Every communication starts with a reset.  Is there any device?
    static Result reset() {
      pull_down();
      wait<490>();
      bool is_present;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        release();
        // Devices wait 15 - 60 us, and pull the bus down for 60 - 240 us
        wait<66>();
        is_present = !Pin::PIN;
      }
      wait<425>();
      if (!Pin::PIN) return Result::BusError;
      return is_present ? Result::Ok : Result::NoDevice;
    }

    static bool read_bit() {
      bool result;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        pull_down();
        wait<2>();
        release();
        // The bit is valid until 15 us after the start.  Weak pull ups need
        // time, therefore read as late as possible: after 12 us, minus the
        // instructions above.
        __builtin_avr_delay_cycles(cycles(10) - 6);
        result = Pin::PIN;
      }
      wait<55>();
      return result;
    }

    static void write_bit(bool bit) {
      if (bit) {
        read_bit();  // Looks the same: a short pulse.
        return;
      }
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        pull_down();
        wait<61>();
        // Nobody else sends now.  If this was the last bit of the command, the
        // device needs the power within 10 us.
        if constexpr (config.parasite_power) power();
        else release();
      }
      wait<4>();
    }

    /// @brief Sends a byte.
    static void write(uint8_t c) {
      for (uint8_t i = 0; i < 8; i++) {
        write_bit(c & 1);
        c >>= 1;
      }
    }

    /// @brief Sends bytes.
    static void write(std::span<const uint8_t> bytes) {
      for (const uint8_t c : bytes) write(c);
    }

    /// @brief Receives a byte.  0xFF if nobody sends anything.
    [[nodiscard]] static uint8_t read() {
      uint8_t c = 0;
      for (uint8_t i = 0; i < 8; i++) c = c >> 1 | (read_bit() ? 0x80 : 0);
      return c;
    }

    /// @brief Receives bytes.
    static void read(std::span<uint8_t> bytes) {
      for (uint8_t& c : bytes) c = read();
    }

    /**
     * @brief Connects the bus with VCC, for devices without their own power supply.
     *
     * Must be called directly after write().  Until the device has finished nothing
     * else is possible.  The next reset() stops it.
     **/
    [[gnu::always_inline]] static void power() requires (config.parasite_power) {
      using enum alibvr::ports::IOReg;
      set<PORTx, true>();
      set<DDRx, true>();
    }

    /// @brief Starts to talk to all devices.  If there is only one, nobody needs to know
    /// its address.
    static Result select_all() {
      const Result result = reset();
      if (result == Result::Ok) write(0xCC);
      return result;
    }

    /// @brief Starts to talk to one device.
    static Result select(const Address& address) {
      const Result result = reset();
      if (result == Result::Ok) {
        write(0x55);
        write(address.bytes);
      }
      return result;
    }

    /**
     * @brief Finds the addresses of all devices.
     *
     * Every address needs about 15 ms.
     **/
    class Search {
      Address address{};
      /// @brief The last bit (1 - 64) where we have continued with the devices, which
      /// have a 0, although there are others with a 1.  0: there was none.
      uint8_t last_branch = 0;
      bool is_finished = false;
      Result error = Result::Ok;

      std::optional<Address> stop(Result result) {
        is_finished = true;
        error = result;
        return {};
      }

    public:
      /// @brief Returns the address of the next device, or nothing if there are no
      /// more, or after an error.
      [[nodiscard]] std::optional<Address> next() {
        if (is_finished) return {};
        if (const Result result = reset(); result != Result::Ok) return stop(result);
        write(0xF0);
        uint8_t branch = 0;
        for (uint8_t number = 1; number <= 64; number++) {
          uint8_t& byte = address.bytes[(number - 1) / 8];
          const uint8_t mask = 1 << ((number - 1) % 8);
          // All devices send their bit, and then the inverted bit.  Zeros win.
          const bool all_are_1 = read_bit();
          const bool all_are_0 = read_bit();
          if (all_are_1 && all_are_0) return stop(Result::NoDevice);  // It was removed.
          bool bit = all_are_1;
          if (!all_are_1 && !all_are_0) {
            // The same way as last time.  Only at the last branch change to 1.
            bit = number < last_branch ? byte & mask : number == last_branch;
            if (!bit) branch = number;
          }
          if (bit) byte |= mask;
          else byte &= ~mask;
          write_bit(bit);  // Devices with another bit wait for the next reset.
        }
        if (!address.is_valid()) return stop(Result::WrongChecksum);
        last_branch = branch;
        is_finished = branch == 0;
        return address;
      }

      /// @brief Has the search worked?  Result::NoDevice if nobody was found.
      Result result() const { return error; }
    };
  };
}

#pragma pop_macro("F_CPU")
