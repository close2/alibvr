#pragma once

#include <stdint.h>
#include <avr/io.h>

#include "twi.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <array>
#include <optional>


/**
 * @file
 *
 * @brief BME280 (temperature, pressure and humidity) and BMP280 (without humidity),
 * connected with I2C.
 *
 * @snippet{trimleft} example_bme280.cpp bme280_ex
 *
 * Nothing waits for a measurement: start() returns immediately.
 **/

#pragma push_macro("F_CPU")
#ifndef F_CPU
#  include "internal/default_f_cpu.h"
#endif

/**
 * @brief Code for the BME280 is in this namespace.
 **/
namespace alibvr::bme280 {

  // [bme280_config]
  /// @brief How often a value is measured to get one result.  More is slower and
  /// has less noise.
  enum class Oversampling : uint8_t { Off, X1, X2, X4, X8, X16 };

  /// @brief Slows down changes of temperature and pressure.  For instance to ignore
  /// a slammed door.
  enum class Filter : uint8_t { Off, X2, X4, X8, X16 };

  enum class Mode : uint8_t {
    /// @brief Sleeps until start() is called, and measures once.
    Forced = 0b01,
    /// @brief Measures again and again, with a pause in between.
    Normal = 0b11
  };

  /// @brief The pause.  The BMP280 waits 2 s instead of Ms10, and 4 s instead of Ms20.
  enum class Pause : uint8_t { Us500, Ms62, Ms125, Ms250, Ms500, Ms1000, Ms10, Ms20 };

  struct Config {
    /// @brief 0x76 if SDO is connected with GND, 0x77 if it is connected with Vcc.
    uint8_t address = 0x76;
    Mode mode = Mode::Forced;
    Oversampling temperature = Oversampling::X1;  // must not be Off
    Oversampling pressure = Oversampling::X1;
    Oversampling humidity = Oversampling::X1;
    Filter filter = Filter::Off;
    /// @brief Only used by Mode::Normal.
    Pause pause = Pause::Ms1000;
    /// @brief Calculates the pressure with 64 bits.  Without it there are rounding
    /// errors of up to 7 Pa.  Needs 1100 bytes of flash.
    bool precise_pressure = false;
  };
  // [bme280_config]

  // [bme280_values]
  struct Values {
    int16_t temperature;  // 1/100 °C
    uint32_t pressure;    // Pa (100 Pa = 1 hPa = 1 mbar).  0 if it is Off.
    uint16_t humidity;    // 1/100 %.  0 if it is Off, or if this is a BMP280.
  };
  // [bme280_values]

  /// @brief The registers 0x88 - 0x9F.  Every sensor has different values.
  struct _Calibration {
    uint16_t t1;
    int16_t t2, t3;
    uint16_t p1;
    int16_t p2, p3, p4, p5, p6, p7, p8, p9;
  };

  struct _HumidityCalibration {
    uint8_t h1;
    int16_t h2;
    uint8_t h3;
    int16_t h4, h5;  // 12 bits
    int8_t h6;
  };

  // Those functions are from the datasheet.

  /// @brief The temperature, which is needed by the other functions.
  constexpr int32_t _fine_temperature(const _Calibration& c, int32_t raw) {
    const int32_t a = (((raw >> 3) - (int32_t(c.t1) << 1)) * c.t2) >> 11;
    const int32_t b = (raw >> 4) - int32_t(c.t1);
    return a + ((((b * b) >> 12) * c.t3) >> 14);
  }

  /// @brief In 1/100 °C
  constexpr int16_t _temperature(int32_t fine) { return (fine * 5 + 128) >> 8; }

  /// @brief In Pa, calculated with 32 bits.
  constexpr uint32_t _pressure(const _Calibration& c, int32_t fine, int32_t raw) {
    int32_t a = (fine >> 1) - 64000;
    const int32_t square = (a >> 2) * (a >> 2);
    int32_t b = (square >> 11) * c.p6;
    b += (a * c.p5) << 1;
    b = (b >> 2) + (int32_t(c.p4) << 16);
    a = (((c.p3 * (square >> 13)) >> 3) + ((c.p2 * a) >> 1)) >> 18;
    a = ((32768 + a) * int32_t(c.p1)) >> 15;
    if (a <= 0) return 0;  // The calibration is wrong.
    uint32_t p = (uint32_t(1048576 - raw) - (b >> 12)) * 3125;
    if (p < 0x80000000) p = (p << 1) / uint32_t(a);
    else p = (p / uint32_t(a)) * 2;
    a = (c.p9 * int32_t(((p >> 3) * (p >> 3)) >> 13)) >> 12;
    b = (int32_t(p >> 2) * c.p8) >> 13;
    return int32_t(p) + ((a + b + c.p7) >> 4);
  }

  /// @brief In Pa, calculated with 64 bits.
  constexpr uint32_t _precise_pressure(const _Calibration& c, int32_t fine, int32_t raw) {
    int64_t a = int64_t(fine) - 128000;
    const int64_t square = a * a;
    int64_t b = square * c.p6;
    b += (a * c.p5) << 17;
    b += int64_t(c.p4) << 35;
    a = ((square * c.p3) >> 8) + ((a * c.p2) << 12);
    a = (((int64_t(1) << 47) + a) * c.p1) >> 33;
    if (a <= 0) return 0;  // The calibration is wrong.
    int64_t p = 1048576 - raw;
    p = (((p << 31) - b) * 3125) / a;
    a = (c.p9 * (p >> 13) * (p >> 13)) >> 25;
    b = (c.p8 * p) >> 19;
    p = ((p + a + b) >> 8) + (int64_t(c.p7) << 4);
    return (p + 128) >> 8;
  }

  /// @brief In 1/100 %
  constexpr uint16_t _humidity(const _HumidityCalibration& c, int32_t fine, uint16_t raw) {
    const int32_t t = fine - 76800;
    const int32_t a = ((int32_t(raw) << 14) - (int32_t(c.h4) << 20) - c.h5 * t + 16384) >> 15;
    const int32_t b = (((t * c.h6) >> 10) * (((t * int32_t(c.h3)) >> 11) + 32768)) >> 10;
    int32_t h = a * (((b + 2097152) * c.h2 + 8192) >> 14);
    h -= ((((h >> 15) * (h >> 15)) >> 7) * int32_t(c.h1)) >> 4;
    if (h < 0) return 0;
    if (h > 419430400) return 10000;
    return ((h >> 12) * 25 + 128) >> 8;  // was 1/1024 %
  }

  /**
   * @brief A sensor.  Has only static functions.
   *
   * @tparam Bus The twi::Master.
   * @tparam config The settings.  See Config.
   **/
  template <typename Bus, Config config = {}>
  class Sensor {
    typedef alibvr::twi::Result Result;
    typedef alibvr::twi::Device<Bus, config.address, std::endian::little> Device;

    static_assert(config.address == 0x76 || config.address == 0x77, "The address must be 0x76 or 0x77.");
    static_assert(config.temperature != Oversampling::Off,
                  "The temperature is needed to calculate the other values.");

    static constexpr bool use_pressure = config.pressure != Oversampling::Off;
    static constexpr bool use_humidity = config.humidity != Oversampling::Off;

    static inline constinit _Calibration calibration = {};
    /// @brief h2 is 0 if there is no humidity sensor.
    static inline constinit _HumidityCalibration humidity_calibration = {};

    template <uint32_t us>
    static void wait() { __builtin_avr_delay_cycles((us * uint64_t(F_CPU) + 999999) / 1000000); }

    static constexpr uint8_t control =
      static_cast<uint8_t>(config.temperature) << 5 | static_cast<uint8_t>(config.pressure) << 2 |
      static_cast<uint8_t>(config.mode);

    static Result read_calibration() {
      std::array<uint8_t, sizeof(_Calibration)> bytes;
      static_assert(sizeof(bytes) == 24);
      const Result result = Device::read_registers(0x88, bytes);
      calibration = std::bit_cast<_Calibration>(bytes);
      return result;
    }

    static Result read_humidity_calibration() {
      const auto h1 = Device::read_register(0xA1);
      if (!h1) return Result::NoDevice;
      uint8_t b[7];
      const Result result = Device::read_registers(0xE1, b);
      if (result != Result::Ok) return result;
      humidity_calibration = {
        .h1 = *h1,
        .h2 = int16_t(b[1] << 8 | b[0]),
        .h3 = b[2],
        // Two signed values with 12 bits share the byte in the middle.
        .h4 = int16_t(int8_t(b[3]) * 16 | (b[4] & 0xF)),
        .h5 = int16_t(int8_t(b[5]) * 16 | b[4] >> 4),
        .h6 = int8_t(b[6])
      };
      return result;
    }

  public:
    /// @brief The longest possible duration of a measurement in ms.
    static constexpr uint8_t duration_ms = [] {
      constexpr auto us = [](Oversampling o) {
        return o == Oversampling::Off ? 0 : 2300ul << (static_cast<uint8_t>(o) - 1);
      };
      uint32_t result = 1250 + us(config.temperature);
      if (use_pressure) result += us(config.pressure) + 575;
      if (use_humidity) result += us(config.humidity) + 575;
      return uint8_t((result + 999) / 1000);
    }();

    /**
     * @brief Resets and configures the sensor, and reads its calibration.  Takes a
     * few ms.
     *
     * The Bus must already be initialized.  Returns Result::NoDevice if there is
     * something else with this address.
     *
     * Mode::Normal immediately starts to measure.
     **/
    static Result init() {
      const auto id = Device::read_register(0xD0);
      const bool is_bme280 = id == uint8_t(0x60);
      if (!is_bme280 && id != uint8_t(0x58)) return Result::NoDevice;

      Result result = Device::write_register(0xE0, 0xB6);  // reset
      if (result != Result::Ok) return result;
      wait<3000>();
      // Bit 0: the calibration is still copied.
      for (uint8_t i = 10; Device::read_register(0xF3).value_or(1) & 1; i--) {
        if (i == 0) return Result::Timeout;
        wait<1000>();
      }

      result = read_calibration();
      if constexpr (use_humidity) {
        humidity_calibration = {};
        if (result == Result::Ok && is_bme280) {
          result = read_humidity_calibration();
          // Has no effect until the control register is written.
          if (result == Result::Ok) {
            result = Device::write_register(0xF2, static_cast<uint8_t>(config.humidity));
          }
        }
      }
      if (result != Result::Ok) return result;
      result = Device::write_register(0xF5, static_cast<uint8_t>(config.pause) << 5 |
                                            static_cast<uint8_t>(config.filter) << 2);
      if constexpr (config.mode == Mode::Normal) {
        if (result == Result::Ok) result = Device::write_register(0xF4, control);
      }
      return result;
    }

    /// @brief Starts a single measurement.  It needs up to #duration_ms.
    static Result start() requires (config.mode == Mode::Forced) {
      return Device::write_register(0xF4, control);
    }

    /// @brief Also false if the sensor doesn't answer.
    [[nodiscard]] static bool is_measuring() { return Device::read_register(0xF3).value_or(0) & 0x08; }

    /// @brief Returns the last result, or nothing if the sensor doesn't answer.
    [[nodiscard]] static std::optional<Values> read() {
      uint8_t b[use_humidity ? 8 : 6];
      if (Device::read_registers(0xF7, b) != Result::Ok) return {};
      constexpr auto raw = [](const uint8_t* bytes) {
        return int32_t(uint32_t(bytes[0]) << 12 | uint16_t(bytes[1] << 4) | bytes[2] >> 4);
      };
      const int32_t fine = _fine_temperature(calibration, raw(b + 3));
      Values result = {_temperature(fine), 0, 0};
      if constexpr (use_pressure) {
        constexpr auto calculate = config.precise_pressure ? _precise_pressure : _pressure;
        result.pressure = calculate(calibration, fine, raw(b));
      }
      if constexpr (use_humidity) {
        if (humidity_calibration.h2 != 0) {
          result.humidity = _humidity(humidity_calibration, fine, b[6] << 8 | b[7]);
        }
      }
      return result;
    }
  };
}

#pragma pop_macro("F_CPU")
