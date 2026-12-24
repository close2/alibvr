#pragma once

#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>

#include "ports.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <optional>


/**
 * @file
 *
 * @brief The humidity and temperature sensors DHT22 (AM2302) and DHT11.
 *
 * @snippet{trimleft} example_dht.cpp dht_ex
 *
 * They only need one pin.  This is not 1-Wire: only one sensor per pin is possible.
 *
 * A bit is a short or a long pulse.  read() measures them, and disables irqs
 * during the important part.
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief DHT22 and DHT11 related code is in this namespace.
 **/
namespace alibvr::dht {

  // [dht_config]
  enum class Type : uint8_t {
    Dht22,  // white, also called AM2302
    Dht11   // blue
  };

  struct Config {
    Type type = Type::Dht22;

    /// @brief The sensor needs a pull up resistor with 5 - 10 kOhm.  Most modules
    /// already have one.  The internal one is only good enough for short cables.
    bool internal_pull_up = true;
  };
  // [dht_config]

  // [dht_measurement]
  struct Measurement {
    /// @brief In 1/10 °C: 215 is 21.5 °C
    int16_t temperature;
    /// @brief In 1/10 %: 423 is 42.3 %
    uint16_t humidity;
  };
  // [dht_measurement]

  /// @brief Converts the 5 bytes of the sensor.  Nothing if the checksum is wrong.
  constexpr std::optional<Measurement> _decode(Type type, const uint8_t (&bytes)[5]) {
    if (uint8_t(bytes[0] + bytes[1] + bytes[2] + bytes[3]) != bytes[4]) return {};
    uint16_t humidity;
    int16_t temperature;
    bool is_negative;
    if (type == Type::Dht22) {
      humidity = bytes[0] << 8 | bytes[1];
      temperature = (bytes[2] & 0x7F) << 8 | bytes[3];
      is_negative = bytes[2] & 0x80;
    } else {
      humidity = bytes[0] * 10 + bytes[1];
      temperature = bytes[2] * 10 + (bytes[3] & 0x7F);
      is_negative = bytes[3] & 0x80;
    }
    return Measurement{is_negative ? int16_t(-temperature) : temperature, humidity};
  }

  /**
   * @brief A sensor.  Has only static functions.
   *
   * @tparam Pin Any pin.
   * @tparam config The settings.  See Config.
   **/
  template <alibvr::ports::IsPin Pin, Config config = {}>
  class Sensor {
    static_assert(F_CPU >= 1000000, "The DHT22 needs at least 1 MHz.");

    /// @brief The longest answer needs 5.4 ms.  If Timer0 can't overflow twice during
    /// this time, the clock doesn't notice that irqs are disabled.  A slow avr
    /// needs too much time for an irq handler between two pulses.
    static constexpr bool allow_irqs = F_CPU > 3000000;

    template <uint32_t us>
    [[gnu::always_inline]] static void wait() {
      __builtin_avr_delay_cycles((us * uint64_t(F_CPU) + 999999) / 1000000);
    }

    [[gnu::always_inline]] static bool is_high() {
      return alibvr::ports::_reg<Pin::port, alibvr::ports::IOReg::PINx>() & _BV(Pin::bit);
    }

    /// @brief Waits for a level.  Returns false after at least `us`.
    template <bool level, uint16_t us>
    [[gnu::always_inline]] static bool wait_for() {
      // One iteration needs at least 5 cycles.
      for (uint16_t i = us * uint64_t(F_CPU) / 5000000 + 1; is_high() != level;) {
        if (--i == 0) return false;
      }
      return true;
    }

    static bool receive(uint8_t (&bytes)[5]) {
      const uint8_t sreg = SREG;
      if constexpr (!allow_irqs) cli();
      Pin::DDR = alibvr::ports::DataDirection::Input;
      if constexpr (config.internal_pull_up) Pin::PORT = 1;

      // The sensor answers after 20 - 200 us with 80 us low and 80 us high.
      wait<5>();
      if (!wait_for<false, 250>() || !wait_for<true, 120>() || !wait_for<false, 120>()) return false;

      for (uint8_t i = 0; i < 40; i++) {
        // Every bit starts with 50 us low.  The next irq must wait until we
        // know the bit.
        if constexpr (allow_irqs) cli();
        if (!wait_for<true, 90>()) return false;
        // 0: 22 - 30 us, 1: 68 - 75 us
        wait<38>();
        const bool bit = is_high();
        if constexpr (allow_irqs) SREG = sreg;
        uint8_t& byte = bytes[i / 8];
        byte = byte << 1 | bit;
        if (bit && !wait_for<false, 60>()) return false;
      }
      return true;
    }

  public:
    static void init() {
      using alibvr::ports::PullUp;
      Pin::setToInput(config.internal_pull_up ? PullUp::On : PullUp::Off);
    }

    /**
     * @brief Asks the sensor.  Returns nothing if there is no sensor, or if the
     * checksum is wrong.
     *
     * Needs 7 ms, with a DHT11 25 ms.  Wait 2 seconds between two calls, also
     * after switching on the sensor.
     *
     * The sensor sends its previous result and starts a new measurement.  If you
     * seldom ask, ignore the first result.
     **/
    [[nodiscard]] static std::optional<Measurement> read() {
      // Never connect the pin with VCC while the sensor might connect it with GND.
      Pin::PORT = 0;
      Pin::DDR = alibvr::ports::DataDirection::Output;
      if constexpr (config.type == Type::Dht22) wait<1500>();
      else wait<20000>();

      uint8_t bytes[5];
      const uint8_t sreg = SREG;
      const bool ok = receive(bytes);
      SREG = sreg;
      if (!ok) return {};
      return _decode(config.type, bytes);
    }
  };
}

#pragma pop_macro("F_CPU")
