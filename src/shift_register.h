#pragma once

#include <stdint.h>
#include <avr/io.h>

#include "ports.h"
#include "spi.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <span>


/**
 * @file
 *
 * @brief More outputs with shift registers (74HC595).
 *
 * @snippet{trimleft} example_shift_register.cpp shift_register_ex
 *
 * Every chip has 8 outputs.  Any number of chips can be connected in a row, and they
 * only need 3 pins of the avr: PIN_MOSI, PIN_SCK and one for the latch.
 *
 * Whenever an output changes, the values of all outputs are sent again.
 **/

/**
 * @brief Shift register related code is in this namespace.
 **/
namespace alibvr::shift_register {

  using alibvr::ports::AnyPin;

  /// @brief The connection of the chips.
  // [shift_register_config]
  struct Config {
    AnyPin latch;  // RCLK, ST_CP
    /// @brief The number of chips.
    uint8_t count = 1;
    /// @brief OE, G.  Without it, the outputs have random values until init().
    AnyPin output_enable = {};

    /// @brief The values of the outputs of every chip after init().  Bit 0 is QA.
    uint8_t initial = 0;
    /// @brief In Hz.  See spi::Config.
    uint32_t max_frequency = 4000000;
  };
  // [shift_register_config]

  /**
   * @brief All outputs of the connected chips.  Has only static functions.
   *
   * Output 0 is QA (Q0) of the first chip, 7 is QH (Q7), 8 is QA of the second chip,...
   * The first chip is the one which is connected to PIN_MOSI.
   *
   * Don't use the functions in irq handlers.
   *
   * @tparam config The settings.  See Config.
   **/
  template <Config config>
  class Outputs {
    static_assert(config.latch.bit >= 0, "Set the pin which is connected to the latch: .latch");
    static_assert(config.count >= 1 && config.count <= 32, "count must be 1 - 32.");

    // The latch stores the values when it rises.  This is the same as the end of the
    // selection of a normal spi device.
    typedef alibvr::spi::Device<alibvr::ports::PinOf<config.latch>,
                                {.max_frequency = config.max_frequency}> Spi;

    /// @brief The values of the outputs.  Shift registers can't be read.
    static inline constinit uint8_t values[config.count] = {};
    /// @brief The number of existing Hold objects.
    static inline constinit uint8_t holds = 0;

    static void send() {
      if (holds != 0) return;
      const auto chips = Spi::select();
      // The first byte moves through all chips to the last one.
      for (uint8_t i = config.count; i-- > 0;) chips.transfer(values[i]);
    }

  public:
    /// @brief The number of outputs.
    static constexpr uint16_t count = config.count * 8;

    /**
     * @brief Configures the pins, and sets all outputs to the initial values.
     *
     * Already sends data: initialize other spi devices before.
     **/
    static void init() {
      typedef alibvr::ports::PinOf<config.output_enable> OutputEnable;
      if constexpr (config.output_enable.bit >= 0) {
        OutputEnable::PORT = 1;  // off
        OutputEnable::DDR = alibvr::ports::DataDirection::Output;
      }
      Spi::init();
      for (uint8_t& c : values) c = config.initial;
      send();
      if constexpr (config.output_enable.bit >= 0) OutputEnable::PORT = 0;
    }

    /// @brief Undo turn_off().
    static void turn_on() requires (config.output_enable.bit >= 0) {
      alibvr::ports::PinOf<config.output_enable>::PORT = 0;
    }

    /// @brief Disconnects all outputs.  They keep their values, which can also be changed
    /// while they are off.
    static void turn_off() requires (config.output_enable.bit >= 0) {
      alibvr::ports::PinOf<config.output_enable>::PORT = 1;
    }

    /// @brief Nothing is sent as long as this object exists.  Returned by hold().
    class Hold {
      friend class Outputs;
      Hold() { holds++; }

    public:
      ~Hold() {
        holds--;
        send();
      }
      Hold(const Hold&) = delete;
      Hold& operator=(const Hold&) = delete;
    };

    /**
     * @brief Changes several outputs at the same time.
     *
     * The new values are sent as soon as the returned object is destroyed.
     **/
    [[nodiscard]] static Hold hold() { return {}; }

    /// @brief Changes one output.  Other numbers than 0 - count - 1 are ignored.
    static void set(uint8_t number, bool value) {
      if (number >= count) return;
      uint8_t& c = values[number / 8];
      const uint8_t mask = 1 << (number % 8);
      if (value) c |= mask;
      else c &= ~mask;
      send();
    }

    /// @brief Returns the value which was set.
    [[nodiscard]] static bool get(uint8_t number) {
      return number < count && (values[number / 8] >> (number % 8) & 1);
    }

    /// @brief Sets the 8 outputs of one chip.  Bit 0 is QA.
    template <uint8_t chip = 0>
    static void write(uint8_t value) {
      static_assert(chip < config.count, "There is no such chip.  The first one has the number 0.");
      values[chip] = value;
      send();
    }

    /// @brief Sets all outputs.  The first byte is for the first chip.
    static void write(std::span<const uint8_t, config.count> bytes) {
      for (uint8_t i = 0; i < config.count; i++) values[i] = bytes[i];
      send();
    }

    /**
     * @brief One output, which can be used similar to a pin of the avr.
     *
     * It is not a ports::IsPin: other drivers need real pins.
     **/
    template <uint8_t number>
    struct Pin {
      static_assert(number < count, "There is no output with this number.  Is .count correct?");

      struct _Port {
        operator bool() const { return values[number / 8] & _BV(number % 8); }

        const _Port& operator=(bool value) const {
          if (value) values[number / 8] |= _BV(number % 8);
          else values[number / 8] &= ~_BV(number % 8);
          send();
          return *this;
        }
        // `Led1::PORT = Led2::PORT;` copies the value.
        const _Port& operator=(const _Port& other) const { return *this = bool(other); }

        constexpr _Port() = default;
        _Port(const _Port&) = delete;
      };

      /// @brief Behaves like a `bool` variable.
      static constexpr _Port PORT{};

      static void toggle() { PORT = !PORT; }
    };
  };
}
