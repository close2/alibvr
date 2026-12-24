#pragma once

#include <stdint.h>
#include <avr/eeprom.h>
#include <avr/io.h>

#include "internal/config.h"
#include "internal/meta.h"

#include <array>
#include <optional>


/**
 * @file
 *
 * @brief Variables, which are still there after the power was turned off.
 *
 * @snippet{trimleft} example_eeprom.cpp eeprom_ex
 *
 * A checksum is stored together with the value.  load() therefore knows if the
 * eeprom is empty, was used by another program, or if the power was turned off in
 * the middle of save().
 **/

/**
 * @brief Eeprom related code is in this namespace.
 **/
namespace alibvr::eeprom {

  /// @brief CRC16 (CCITT)
  constexpr uint16_t _crc(uint16_t crc, uint8_t c) {
    crc ^= uint16_t(c) << 8;
    for (uint8_t i = 0; i < 8; i++) crc = crc & 0x8000 ? crc << 1 ^ 0x1021 : crc << 1;
    return crc;
  }

  /**
   * @brief A value in the eeprom.  Has only static functions.
   *
   * @tparam T The type.  Often a struct with all settings.  Must not contain
   * pointers.
   * @tparam address_ The position in the eeprom: 0 - 1023.  Use `end` of the
   * previous variable for the next one.
   * @tparam version Change it, whenever you modify the struct.  Otherwise old
   * values are misinterpreted if the size is still the same.
   **/
  template <typename T, uint16_t address_ = 0, uint8_t version = 0>
    requires std::is_trivially_copyable_v<T>
  class Variable {
    typedef std::array<uint8_t, sizeof(T)> Bytes;

    static constexpr uint16_t checksum(const Bytes& bytes) {
      uint16_t crc = _crc(0, version + 1);
      for (const uint8_t c : bytes) crc = _crc(crc, c);
      return crc;
    }

    /// @brief If an empty eeprom was valid, the checksum would be useless.
    static consteval bool detects_empty_eeprom() {
      Bytes bytes{};
      for (uint8_t& c : bytes) c = 0xFF;
      return checksum(bytes) != 0xFFFF;
    }
    static_assert(detects_empty_eeprom(), "Bad luck.  Please use another version.");

    static Bytes read_bytes() {
      Bytes bytes;
      eeprom_read_block(bytes.data(), pointer(0), sizeof(T));
      return bytes;
    }

    static uint8_t* pointer(uint16_t offset) { return reinterpret_cast<uint8_t*>(address + offset); }

  public:
    static constexpr uint16_t address = address_;
    /// @brief The first address, which isn't used by this variable.
    static constexpr uint16_t end = address + sizeof(T) + 2;
    static_assert(uint32_t(address) + sizeof(T) + 2 <= E2END + 1, "The eeprom only has 1024 bytes.");

    /// @brief Returns nothing if there isn't a valid value.
    [[nodiscard]] static std::optional<T> load() {
      const Bytes bytes = read_bytes();
      const uint16_t expected = eeprom_read_word(reinterpret_cast<uint16_t*>(pointer(sizeof(T))));
      if (checksum(bytes) != expected) return {};
      return std::bit_cast<T>(bytes);
    }

    /**
     * @brief Stores the value.
     *
     * Every byte needs 3.4 ms and survives 100'000 changes.  Bytes which are already
     * correct aren't written.
     **/
    static void save(const T& value) {
      const auto bytes = std::bit_cast<Bytes>(value);
      eeprom_update_block(bytes.data(), pointer(0), sizeof(T));
      eeprom_update_word(reinterpret_cast<uint16_t*>(pointer(sizeof(T))), checksum(bytes));
    }

    /// @brief load() will return nothing.
    static void erase() {
      eeprom_update_word(reinterpret_cast<uint16_t*>(pointer(sizeof(T))), ~checksum(read_bytes()));
    }
  };
}
