#pragma once

#include <stdint.h>

#include "clock.h"
#include "onewire.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"

#include <optional>


/**
 * @file
 *
 * @brief The temperature sensor DS18B20.
 *
 * @snippet{trimleft} example_ds18b20.cpp ds18b20_ex
 *
 * A measurement needs up to 750 ms.  The program doesn't have to wait: start()
 * and read() are two functions.
 **/


/**
 * @brief DS18B20 related code is in this namespace.
 **/
namespace alibvr::ds18b20 {

  using onewire::Address;
  using onewire::Result;

  // [ds18b20_resolution]
  enum class Resolution : uint8_t {
    Bits9,   // 0.5 °C, 100 ms
    Bits10,  // 0.25 °C, 200 ms
    Bits11,  // 0.125 °C, 400 ms
    Bits12   // 0.0625 °C, 800 ms
  };
  // [ds18b20_resolution]

  /// @brief A temperature between -55 °C and 125 °C.
  struct Temperature {
    /// @brief The exact value, in 1/16 °C.
    int16_t sixteenths;

    /// @brief In 1/10 °C: 215 is 21.5 °C
    constexpr int16_t tenths() const { return (sixteenths * 10 + 8) >> 4; }
    /// @brief In °C.
    constexpr int8_t degrees() const { return (sixteenths + 8) >> 4; }
    constexpr auto operator<=>(const Temperature&) const = default;
  };

  /// @brief The family code: the first byte of the address.
  inline constexpr uint8_t family = 0x28;

  /**
   * @brief All sensors on a bus.  Has only static functions.
   *
   * @tparam Bus The onewire::Bus.
   * @tparam resolution Less is faster.
   **/
  template <typename Bus, Resolution resolution = Resolution::Bits12>
  class Sensors {
    /// @brief Bytes 2, 3 and 4 of the memory.  The first two are the limits for the
    /// alarm.  We don't use it.  But if a sensor has other values, it was switched off
    /// and on again since start().
    static constexpr uint8_t settings[] = {
      0x7F, 0x80, uint8_t(static_cast<uint8_t>(resolution) << 5 | 0x1F)};

    static inline constinit bool is_measuring = false;
    static inline constinit uint32_t start_time = 0;

    static Result start(auto select) {
      is_measuring = false;
      Result result = select();
      if (result != Result::Ok) return result;
      Bus::write(0x4E);
      Bus::write(settings);
      result = select();
      if (result != Result::Ok) return result;
      Bus::write(0x44);
      if constexpr (Bus::has_parasite_power) Bus::power();
      start_time = alibvr::clock::now<uint32_t>();
      is_measuring = true;
      return result;
    }

    static std::optional<Temperature> read(auto select) {
      if (!is_finished() || select() != Result::Ok) return {};
      Bus::write(0xBE);
      uint8_t bytes[9];
      Bus::read(bytes);
      if (onewire::crc8(bytes) != 0) return {};
      for (uint8_t i = 0; i < 3; i++) if (bytes[2 + i] != settings[i]) return {};
      // The lowest bits are undefined, if the resolution is lower.
      constexpr uint8_t undefined = (0b1000 >> static_cast<uint8_t>(resolution)) - 1;
      return Temperature{int16_t(bytes[1] << 8 | (bytes[0] & uint8_t(~undefined)))};
    }

  public:
    /// @brief The longest time from the datasheet, plus 7% because the internal
    /// oscillator of the avr isn't precise.
    static constexpr uint16_t measurement_ms = 100 << static_cast<uint8_t>(resolution);

    /// @brief How long a task should pause.
    ///
    /// The pause of a task includes the time the task itself needs:  this value is
    /// 50 ms longer than the measurement, for start(), read() and something else.
    static constexpr uint32_t measurement_units =
      alibvr::clock::ms_to_units<measurement_ms + 50>();

    /// @brief Is this the address of a DS18B20?
    static constexpr bool is_sensor(const Address& address) { return address.family() == family; }

    static void init() { Bus::init(); }

    /// @brief Starts a measurement of all sensors.  Needs 6 ms.
    static Result start() { return start(Bus::select_all); }

    /// @brief Starts a measurement of a single sensor.  Needs 16 ms.
    static Result start(const Address& address) {
      return start([&] { return Bus::select(address); });
    }

    /// @brief Has the measurement finished?  Also true if there was none.
    [[nodiscard]] static bool is_finished() {
      if (is_measuring && alibvr::clock::duration_passed(start_time, alibvr::clock::ms_to_units<measurement_ms>())) {
        is_measuring = false;
      }
      return !is_measuring;
    }

    /**
     * @brief The result, if there is only one sensor (and nothing else) on the bus.
     *
     * Returns nothing if
     * - the measurement hasn't finished,
     * - there is no sensor, or the checksum is wrong,
     * - the sensor hasn't been started, or has lost power since then.
     *
     * Needs 7 ms.
     **/
    [[nodiscard]] static std::optional<Temperature> read() { return read(Bus::select_all); }

    /// @brief The result of one sensor.  Needs 12 ms.
    [[nodiscard]] static std::optional<Temperature> read(const Address& address) {
      if (!is_sensor(address)) return {};
      return read([&] { return Bus::select(address); });
    }
  };
}
