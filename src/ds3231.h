#pragma once

#include <stdint.h>
#include <avr/io.h>

#include "twi.h"
#include "internal/config.h"
#include "internal/meta.h"

#include <array>
#include <compare>
#include <optional>


/**
 * @file
 *
 * @brief DS3231, a very precise clock with a battery (I2C).
 *
 * @snippet{trimleft} example_ds3231.cpp ds3231_ex
 **/

/**
 * @brief Code for the DS3231 is in this namespace.
 **/
namespace alibvr::ds3231 {

  /// @brief A date and a time.  Can be compared with <, ==,...
  // [ds3231_date_time]
  struct DateTime {
    uint16_t year = 2000;  // 2000 - 2099
    uint8_t month = 1;     // 1 - 12
    uint8_t day = 1;       // 1 - 31
    uint8_t hour = 0;      // 0 - 23
    uint8_t minute = 0;    // 0 - 59
    uint8_t second = 0;    // 0 - 59

    /// @brief 1 (Monday) - 7 (Sunday)
    constexpr uint8_t weekday() const;
    /// @brief False for a date which doesn't exist, for instance February 30.
    constexpr bool is_valid() const;

    constexpr auto operator<=>(const DateTime&) const = default;
  };
  // [ds3231_date_time]

  constexpr uint8_t _days_in_month(uint16_t year, uint8_t month) {
    if (month == 2) return year % 4 == 0 ? 29 : 28;  // also correct for 2000
    // 31: 1, 3, 5, 7, 8, 10, 12
    return 30 + ((month ^ month >> 3) & 1);
  }

  constexpr uint8_t DateTime::weekday() const {
    // January 1, 2000 was a Saturday.  A year has 52 weeks and one day.
    const uint8_t years = year - 2000;
    uint16_t days = 5 + years + (years + 3) / 4 + (day - 1);
    for (uint8_t m = 1; m < month; m++) days += _days_in_month(year, m);
    return days % 7 + 1;
  }

  constexpr bool DateTime::is_valid() const {
    return year >= 2000 && year <= 2099 && month >= 1 && month <= 12 &&
           day >= 1 && day <= _days_in_month(year, month) && hour <= 23 && minute <= 59 && second <= 59;
  }

  /**
   * @brief The time when the program was compiled.
   *
   * `build_time(__DATE__, __TIME__)`
   **/
  consteval DateTime build_time(const char (&date)[12], const char (&time)[9]) {
    // "Jan  1 2026" and "12:34:56"
    constexpr auto number = [](const char* text) {
      return uint8_t((text[0] == ' ' ? 0 : text[0] - '0') * 10 + text[1] - '0');
    };
    constexpr char names[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    uint8_t month = 0;
    for (uint8_t i = 0; i < 12; i++) {
      const char* name = names + 3 * i;
      if (name[0] == date[0] && name[1] == date[1] && name[2] == date[2]) month = i + 1;
    }
    return {uint16_t(number(date + 7) * 100 + number(date + 9)), month, number(date + 4),
            number(time), number(time + 3), number(time + 6)};
  }

  /// @brief How often there is an alarm.
  // [ds3231_every]
  enum class Every : uint8_t {
    // The number of registers which are compared.
    Second = 0,
    /// @brief If the second is the same.
    Minute = 1,
    /// @brief If minute and second are the same.
    Hour = 2,
    /// @brief If hour, minute and second are the same.
    Day = 3
  };
  // [ds3231_every]

  /// @brief The frequency of the square wave.  The values are written to RS2 and
  /// RS1.
  enum class Frequency : uint8_t {
    Hz1 = 0 << 3,
    Hz1024 = 1 << 3,
    Hz4096 = 2 << 3,
    Hz8192 = 3 << 3
  };

  constexpr uint8_t _to_bcd(uint8_t value) { return value / 10 << 4 | value % 10; }
  constexpr uint8_t _from_bcd(uint8_t bcd) { return (bcd >> 4) * 10 + (bcd & 0xF); }

  /**
   * @brief The clock.  Has only static functions.
   *
   * The pin INT/SQW is an open drain output: use an input with a pull up resistor.
   *
   * @tparam Bus The twi::Master.  Up to 400 kHz.
   **/
  template <typename Bus>
  class Clock {
    typedef alibvr::twi::Result Result;
    static constexpr uint8_t address = 0x68;
    typedef alibvr::twi::Device<Bus, address> Device;

    static constexpr uint8_t alarm_register = 0x07;
    static constexpr uint8_t control_register = 0x0E;
    static constexpr uint8_t status_register = 0x0F;
    static constexpr uint8_t temperature_register = 0x11;

    // The control register.  Bit 7 (EOSC) must be 0: the clock also runs with the battery.
    static constexpr uint8_t intcn = _BV(2);
    static constexpr uint8_t a1ie = _BV(0);

    // The status register
    static constexpr uint8_t osf = _BV(7);
    static constexpr uint8_t a1f = _BV(0);
    /// @brief Writing a 1 doesn't change those flags.
    static constexpr uint8_t flags = osf | _BV(1) | a1f;

    static Result clear_flag(uint8_t flag) {
      const auto status = Device::read_register(status_register);
      if (!status) return Result::NoDevice;
      // The other flags must be 1.  Otherwise an alarm which occurs right now is lost.
      return Device::write_register(status_register, (*status | flags) & ~flag);
    }

    static uint8_t decode_hour(uint8_t value) {
      if (!(value & 0x40)) return _from_bcd(value & 0x3F);
      // Another program uses 12 hours.  12 AM is 0, 12 PM is 12.
      const uint8_t hour = _from_bcd(value & 0x1F) % 12;
      return value & 0x20 ? hour + 12 : hour;
    }

  public:
    [[nodiscard]] static bool is_present() { return Device::is_present(); }

    /// @brief Returns the time, or nothing if the clock doesn't answer, or if the
    /// answer isn't a valid time.
    [[nodiscard]] static std::optional<DateTime> now() {
      // The clock copies all registers at the start.  They always belong together.
      uint8_t bytes[7];
      if (Device::read_registers(0, bytes) != Result::Ok) return {};
      const DateTime time{
        .year = uint16_t(2000 + _from_bcd(bytes[6])),
        .month = _from_bcd(bytes[5] & 0x1F),
        .day = _from_bcd(bytes[4] & 0x3F),
        .hour = decode_hour(bytes[2]),
        .minute = _from_bcd(bytes[1] & 0x7F),
        .second = _from_bcd(bytes[0] & 0x7F)
      };
      // If the connection breaks, all bytes are 0xFF.
      if (!time.is_valid()) return {};
      return time;
    }

    /// @brief Sets the time.  It must be valid.  See DateTime::is_valid().
    static Result set(const DateTime& time) {
      const std::array<uint8_t, 8> bytes = {
        0x00,  // the first register
        _to_bcd(time.second), _to_bcd(time.minute), _to_bcd(time.hour),
        time.weekday(), _to_bcd(time.day), _to_bcd(time.month), _to_bcd(time.year - 2000)
      };
      const Result result = Bus::write(address, bytes);
      return result == Result::Ok ? clear_flag(osf) : result;
    }

    /**
     * @brief Was the clock stopped since the last set()?
     *
     * This happens if the battery is empty or was changed.
     *
     * Returns false if the clock doesn't answer:  a bad connection must not be a reason to
     * overwrite the correct time.  In this case now() returns nothing.
     **/
    [[nodiscard]] static bool has_lost_time() {
      return Device::read_register(status_register).value_or(0) & osf;
    }

    /// @brief In 1/4 °C.  Measured every 64 seconds.  The precision is +-3 °C.
    [[nodiscard]] static std::optional<int16_t> temperature() {
      const auto value = Device::template read_register<int16_t>(temperature_register);
      if (!value) return {};
      return int16_t(*value >> 6);
    }

    /**
     * @brief The pin INT/SQW becomes low, regularly or at a specific time.
     *
     * It stays low until you call clear_alarm().
     *
     * @tparam every Which of the arguments must match.
     **/
    template <Every every>
    static Result set_alarm(uint8_t hour = 0, uint8_t minute = 0, uint8_t second = 0) {
      // Bit 7: ignore this value.  (The last one is the day.)
      constexpr uint8_t count = static_cast<uint8_t>(every);
      constexpr auto ignore = [](uint8_t number) { return uint8_t(number >= count ? 0x80 : 0); };
      const std::array<uint8_t, 5> bytes = {
        alarm_register,
        uint8_t(_to_bcd(second) | ignore(0)), uint8_t(_to_bcd(minute) | ignore(1)),
        uint8_t(_to_bcd(hour) | ignore(2)), 0x80 | 1
      };
      Result result = Bus::write(address, bytes);
      if (result == Result::Ok) result = clear_flag(a1f);
      if (result == Result::Ok) result = Device::write_register(control_register, intcn | a1ie);
      return result;
    }

    /// @brief Has there been an alarm since the last clear_alarm()?
    [[nodiscard]] static bool is_alarm() {
      return Device::read_register(status_register).value_or(0) & a1f;
    }

    /// @brief Releases the pin INT/SQW until the next alarm.
    static Result clear_alarm() { return clear_flag(a1f); }

    /// @brief No alarms and no square wave.
    static Result turn_off_output() { return Device::write_register(control_register, intcn); }

    /// @brief INT/SQW becomes a precise clock signal.  There are no alarms.
    static Result start_square_wave(Frequency frequency) {
      return Device::write_register(control_register, static_cast<uint8_t>(frequency));
    }
  };
}
