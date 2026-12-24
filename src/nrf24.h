#pragma once

#include <stdint.h>
#include <avr/io.h>

#include "ports.h"
#include "spi.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <array>
#include <optional>
#include <span>


/**
 * @file
 *
 * @brief Sends and receives packets with a nRF24L01+ (2.4 GHz radio).
 *
 * @snippet{trimleft} example_nrf24.cpp nrf24_ex
 *
 * The radio calculates checksums, acknowledges packets and sends them again if there was
 * no answer.
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief Code for the nRF24L01+ is in this namespace.
 **/
namespace alibvr::nrf24 {

  using alibvr::ports::AnyPin;

  // [nrf24_result]
  enum class [[nodiscard]] Result : uint8_t {
    Ok,
    /// @brief Nobody has acknowledged the packet.  It might have been received anyway, if
    /// only the answer was lost.
    NoAck,
    /// @brief 0, more than 32 bytes, or more than payload_size.
    WrongSize,
    /// @brief The radio doesn't answer.  Usually something is wrong with the wires.
    Timeout
  };
  // [nrf24_result]

  // [nrf24_enums]
  /// @brief Slower is better: the range is longer.
  enum class DataRate : uint8_t { Kbit250, Mbit1, Mbit2 };

  /// @brief In dBm.  0 dBm is 1 mW.
  enum class Power : uint8_t { Minus18, Minus12, Minus6, Max0 };
  // [nrf24_enums]

  // [nrf24_config]
  struct Config {
    AnyPin ce;
    AnyPin select;  // CSN
    /// @brief Optional.  is_available() doesn't have to ask the radio.
    AnyPin irq = {};

    /// @brief The own address.  Not necessary if you only send.
    uint64_t address = 0;
    /// @brief The radio can have 4 more addresses.  They only have a different last byte.
    /// 0: not used.
    std::array<uint8_t, 4> more_addresses = {};
    /// @brief In bytes, 3 - 5.
    uint8_t address_width = 5;

    // Those settings must be the same for both sides:

    /// @brief 0 - 125.  The frequency is 2400 + channel MHz.
    uint8_t channel = 76;
    DataRate data_rate = DataRate::Mbit1;
    /// @brief 1 - 32 bytes.  0: every packet may have a different size.
    uint8_t payload_size = 0;
    bool auto_ack = true;

    Power power = Power::Max0;
    /// @brief How often a packet is sent again, if there is no answer (0 - 15).
    uint8_t retries = 15;
    /// @brief The time between two tries: 250 - 4000, in steps of 250.  Use different
    /// values if several devices send at the same time.
    uint16_t retry_delay_us = 1500;

    uint32_t spi_frequency = 4000000;
  };
  // [nrf24_config]

  /// @brief A received packet.
  // [nrf24_packet]
  struct Packet {
    /// @brief The number of bytes.
    uint8_t size;
    /// @brief 1: Config::address, 2 - 5: Config::more_addresses
    uint8_t pipe;
  };
  // [nrf24_packet]

  enum class _Register : uint8_t {
    Config = 0x00, EnableAck = 0x01, EnableAddress = 0x02, AddressWidth = 0x03, Retries = 0x04,
    Channel = 0x05, RfSetup = 0x06, Status = 0x07, ReceiveAddress0 = 0x0A, SendAddress = 0x10,
    PayloadSize0 = 0x11, FifoStatus = 0x17, DynamicPayload = 0x1C, Feature = 0x1D
  };

  enum class _Command : uint8_t {
    WriteRegister = 0x20, Activate = 0x50, ReadPayloadSize = 0x60, ReadPayload = 0x61,
    WritePayload = 0xA0, FlushTx = 0xE1, FlushRx = 0xE2, Nop = 0xFF
  };

  /// @brief Everything with a fixed size, which can be sent as bytes.
  template <typename T>
  concept Payload = std::is_trivially_copyable_v<T> && sizeof(T) <= 32 &&
                    !std::is_convertible_v<const T&, std::span<const uint8_t>>;

  /**
   * @brief A nRF24L01+.  Has only static functions.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config>
  class Radio {
    static_assert(config.ce.bit >= 0 && config.select.bit >= 0, "Set the pins .ce and .select.");
    static_assert(config.channel <= 125, "The channel must be 0 - 125.");
    static_assert(config.address_width >= 3 && config.address_width <= 5, "An address has 3 - 5 bytes.");
    static_assert(config.address >> (8 * config.address_width) == 0,
                  "The address doesn't fit into address_width.");
    static_assert(config.payload_size <= 32, "A packet has at most 32 bytes.");
    static_assert(config.auto_ack || config.payload_size != 0,
                  "Without auto_ack a payload_size is necessary.");
    static_assert(config.retries <= 15, "Only 15 retries are possible.");
    static_assert(config.retry_delay_us >= 250 && config.retry_delay_us <= 4000 &&
                  config.retry_delay_us % 250 == 0,
                  "retry_delay_us must be 250 - 4000, in steps of 250.");
    static_assert(config.data_rate != DataRate::Kbit250 || config.retry_delay_us >= 500,
                  "With 250 kbit/s the acknowledgement needs up to 500 us.");
    static_assert(config.spi_frequency <= 10000000, "The radio only supports 10 MHz.");

    typedef alibvr::ports::PinOf<config.ce> Ce;
    typedef alibvr::ports::PinOf<config.irq> Irq;
    typedef alibvr::spi::Device<alibvr::ports::PinOf<config.select>,
                                {.max_frequency = config.spi_frequency}> Spi;
    typedef _Register Register;
    typedef _Command Command;

    static constexpr bool has_irq = config.irq.bit >= 0;
    static constexpr bool is_dynamic = config.payload_size == 0;

    // CONFIG:  RX_DR is the only irq.  2 bytes checksum.
    static constexpr uint8_t power_up = 0b00111110;
    static constexpr uint8_t receive_mode = 0b1;
    // STATUS
    static constexpr uint8_t max_retries = 0x10;
    static constexpr uint8_t data_sent = 0x20;
    static constexpr uint8_t data_received = 0x40;
    // FIFO_STATUS
    static constexpr uint8_t rx_empty = 0x01;

    static constexpr uint8_t rf_setup =
      (config.data_rate == DataRate::Kbit250 ? 0x20 : config.data_rate == DataRate::Mbit2 ? 0x08 : 0) |
      static_cast<uint8_t>(config.power) << 1;

    /// @brief Which addresses are used for receiving.  Pipe 0 is only used for the
    /// acknowledgement of our own packets.
    static constexpr uint8_t pipes = [] {
      uint8_t result = config.address != 0 ? 0b10 : 0;
      for (uint8_t i = 0; i < 4; i++) {
        if (config.more_addresses[i] != 0) result |= 0b100 << i;
      }
      return result;
    }();
    static_assert(config.address != 0 || pipes == 0, "more_addresses needs an address as well.");
    static_assert([] {
      for (uint8_t i = 0; i < 4; i++) {
        const uint8_t last = config.more_addresses[i];
        if (last == 0) continue;
        if (last == uint8_t(config.address)) return false;
        for (uint8_t j = 0; j < i; j++) if (config.more_addresses[j] == last) return false;
      }
      return true;
    }(), "more_addresses must be different.");

    /// @brief The longest possible time of send(), in steps of 10 us.
    static constexpr uint16_t send_timeout = [] {
      constexpr uint32_t kbits =
        config.data_rate == DataRate::Kbit250 ? 250 : config.data_rate == DataRate::Mbit1 ? 1000 : 2000;
      // Preamble, address, 9 bits, payload and checksum
      constexpr uint32_t packet_us = ((2 + config.address_width + 32 + 2) * 8 + 9) * 1000ul / kbits;
      constexpr uint32_t us = (config.retries + 1) * (130 + packet_us + config.retry_delay_us);
      return us / 10 + 200;
    }();

    static inline constinit bool is_listening = false;
    /// @brief Only with irq pin:  are there more packets, although the pin is high?
    static inline constinit bool has_more = false;

    template <uint32_t us>
    static void wait() { __builtin_avr_delay_cycles((us * uint64_t(F_CPU) + 999999) / 1000000); }

    /// @brief Returns the status.
    static uint8_t command(Command c) { return Spi::select().transfer(static_cast<uint8_t>(c)); }

    static uint8_t read(Register number) {
      const auto device = Spi::select();
      device.transfer(static_cast<uint8_t>(number));
      return device.transfer();
    }

    static void write(uint8_t number, uint8_t value) {
      const auto device = Spi::select();
      device.transfer(static_cast<uint8_t>(Command::WriteRegister) | number);
      device.transfer(value);
    }
    static void write(Register number, uint8_t value) { write(static_cast<uint8_t>(number), value); }

    /// @brief The last byte (the lowest one) is sent first.
    static void write_address(uint8_t number, uint64_t address) {
      const auto bytes = std::bit_cast<std::array<uint8_t, 8>>(address);
      const auto device = Spi::select();
      device.transfer(static_cast<uint8_t>(Command::WriteRegister) | number);
      device.write(std::span(bytes).first(config.address_width));
    }

    /// @brief Turns the radio off, it is in standby mode then.
    static void stop() { Ce::PORT = 0; }
    static void start() {
      Ce::PORT = 1;
      wait<10>();  // The shortest possible pulse.  Also necessary before the next command.
    }

    static void set_mode(bool receive) {
      stop();
      write(Register::Config, receive ? power_up | receive_mode : power_up);
      // The last address we have sent to must not be used as our own address.
      write(Register::EnableAddress, receive ? pipes : 0b1);
      is_listening = receive;
    }

    static void write_payload(std::span<const uint8_t> bytes) {
      const auto device = Spi::select();
      device.transfer(static_cast<uint8_t>(Command::WritePayload));
      device.write(bytes);
      for (uint8_t i = bytes.size(); i < config.payload_size; i++) device.transfer(0);
    }

    static Result wait_until_sent() {
      for (uint16_t i = send_timeout; i > 0; i--) {
        const uint8_t status = command(Command::Nop);
        if (status & 0x80) break;  // Always 0.  There is no radio.
        if (status & data_sent) return Result::Ok;
        if (status & max_retries) return Result::NoAck;
        wait<10>();
      }
      return Result::Timeout;
    }

  public:
    /**
     * @brief Configures the pins and the radio.  Takes 105 ms.
     *
     * If there are other devices at the same spi bus, initialize all of them before you
     * use the first one.
     *
     * Call listen() if you want to receive something.
     **/
    static void init() {
      static_assert(!has_irq || config.irq.bit < 8);
      using alibvr::ports::DataDirection;
      Spi::init();
      Ce::PORT = 0;
      Ce::DDR = DataDirection::Output;
      if constexpr (has_irq) Irq::setToInput(alibvr::ports::PullUp::Off);
      wait<100000>();  // The radio needs this time after it is connected to power.

      write(Register::Config, 0b00001000);  // power down
      write(Register::EnableAck, config.auto_ack ? 0x3F : 0);
      write(Register::AddressWidth, config.address_width - 2);
      write(Register::Retries, (config.retry_delay_us / 250 - 1) << 4 | config.retries);
      write(Register::Channel, config.channel);
      write(Register::RfSetup, rf_setup);

      write(Register::Feature, is_dynamic ? 0b100 : 0);
      if constexpr (is_dynamic) {
        if (read(Register::Feature) != 0b100) {
          // Old radios (without +) and some clones have to be unlocked first.
          {
            const auto device = Spi::select();
            device.transfer(static_cast<uint8_t>(Command::Activate));
            device.transfer(0x73);
          }
          write(Register::Feature, 0b100);
        }
      }
      write(Register::DynamicPayload, is_dynamic ? 0x3F : 0);

      constexpr uint8_t address0 = static_cast<uint8_t>(Register::ReceiveAddress0);
      constexpr uint8_t size0 = static_cast<uint8_t>(Register::PayloadSize0);
      if constexpr (pipes != 0) write_address(address0 + 1, config.address);
      for (uint8_t i = 0; i < 4; i++) {
        if (config.more_addresses[i] != 0) write(address0 + 2 + i, config.more_addresses[i]);
      }
      if constexpr (!is_dynamic) {
        for (uint8_t i = 0; i < 6; i++) write(size0 + i, config.payload_size);
      }

      command(Command::FlushTx);
      command(Command::FlushRx);
      write(Register::Status, data_received | data_sent | max_retries);  // 1 clears the flags
      is_listening = false;
      has_more = false;
      turn_on();
    }

    /// @brief Does the radio answer?  Call init() first.
    [[nodiscard]] static bool is_connected() {
      return read(Register::Channel) == config.channel &&
             read(Register::AddressWidth) == config.address_width - 2;
    }

    /// @brief Uses less than 1 uA.  All settings are kept.
    static void turn_off() {
      stop();
      is_listening = false;
      write(Register::Config, power_up & ~0b10);
    }

    /// @brief Only necessary after turn_off().  Takes 5 ms.
    static void turn_on() {
      write(Register::Config, power_up);
      wait<5000>();  // Datasheet: 1.5 ms, but many modules need more
    }

    /// @brief Starts to receive.  send() interrupts it only for a short time.
    static void listen() {
      static_assert(pipes != 0, "Without .address nothing can be received.");
      set_mode(true);
      start();
    }

    /// @brief Stops to receive.  Saves power: 26 uA instead of 13 mA.
    static void stop_listening() { set_mode(false); }

    /**
     * @brief Sends a packet, and waits until it is acknowledged.
     *
     * If nobody answers this takes (retries + 1) * (retry_delay_us + time of the packet).
     * With the default settings about 30 ms.
     *
     * If payload_size is set, 0s are added to shorter packets.
     **/
    static Result send(uint64_t address, std::span<const uint8_t> bytes) {
      if (bytes.empty() || bytes.size() > (is_dynamic ? 32 : config.payload_size)) return Result::WrongSize;
      const bool was_listening = is_listening;
      set_mode(false);
      write_address(static_cast<uint8_t>(Register::SendAddress), address);
      // The acknowledgement has the same address.
      write_address(static_cast<uint8_t>(Register::ReceiveAddress0), address);
      write(Register::Status, data_sent | max_retries);
      write_payload(bytes);
      start();
      const Result result = wait_until_sent();
      stop();
      write(Register::Status, data_sent | max_retries);
      // A packet without acknowledgement stays in the radio.
      if (result != Result::Ok) command(Command::FlushTx);
      if constexpr (pipes != 0) if (was_listening) listen();
      return result;
    }

    /// @brief Sends a struct or a number.
    template <Payload T>
    static Result send(uint64_t address, const T& value) {
      static_assert(is_dynamic || sizeof(T) <= config.payload_size, "This is longer than payload_size.");
      return send(address, std::span(reinterpret_cast<const uint8_t*>(&value), sizeof(T)));
    }

    /// @brief Is there a packet, which can be received?
    [[nodiscard]] static bool is_available() {
      if constexpr (has_irq) return has_more || !Irq::PIN;
      else return !(read(Register::FifoStatus) & rx_empty);
    }

    /**
     * @brief Returns the next packet, or nothing if there is none.  Doesn't wait.
     *
     * The radio stores up to 3 packets.
     *
     * @param bytes If this is shorter than the packet, the rest is lost.
     **/
    [[nodiscard]] static std::optional<Packet> receive(std::span<uint8_t> bytes) {
      if (!is_available()) return {};
      uint8_t size = config.payload_size;
      if constexpr (is_dynamic) {
        const auto device = Spi::select();
        device.transfer(static_cast<uint8_t>(Command::ReadPayloadSize));
        size = device.transfer();
      }
      uint8_t pipe = 7;
      if (size > 0 && size <= 32) {
        const auto device = Spi::select();
        pipe = device.transfer(static_cast<uint8_t>(Command::ReadPayload)) >> 1 & 0b111;
        for (uint8_t i = 0; i < size; i++) {
          const uint8_t c = device.transfer();
          if (i < bytes.size()) bytes[i] = c;
        }
      } else {
        command(Command::FlushRx);  // According to the datasheet the packet is broken
      }
      write(Register::Status, data_received);
      // The pin only reports new packets.
      if constexpr (has_irq) has_more = !(read(Register::FifoStatus) & rx_empty);
      if (pipe < 1 || pipe > 5) return {};  // 7: empty.  0: no radio
      return Packet{size, pipe};
    }

    /// @brief The same for a struct or a number.  Packets with a different size are ignored.
    template <Payload T>
    [[nodiscard]] static std::optional<T> receive() {
      static_assert(is_dynamic || sizeof(T) <= config.payload_size, "This is longer than payload_size.");
      std::array<uint8_t, sizeof(T)> bytes;
      const std::optional<Packet> packet = receive(bytes);
      if (!packet || packet->size != (is_dynamic ? sizeof(T) : config.payload_size)) return {};
      return std::bit_cast<T>(bytes);
    }
  };
}

#pragma pop_macro("F_CPU")
