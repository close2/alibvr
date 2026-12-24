#pragma once

#include <stdint.h>
#include <util/atomic.h>

#include "internal/config.h"

#include <atomic>

/**
 * @file
 *
 * @brief Ring buffers for bytes, which may be used to exchange data
 * between an irq handler and the main program.
 *
 * It is safe if one side only calls push() and the other side only calls
 * pop(), without disabling irqs.  If there is more than one side which
 * calls push() (or pop()), you have to disable irqs.
 **/

namespace alibvr::buffer {

  /// @brief The settings of a Buffer.
  struct Config {
    /// @brief Every byte has an additional bit.
    bool markers = false;
    /// @brief If the buffer is full, push() removes the oldest byte.
    /// Otherwise push() ignores the new byte.
    bool overwrite_if_full = false;
  };

  /// @brief One bit for every byte in the buffer.
  template <bool used, uint16_t slots>
  struct Markers {
    uint8_t bytes[(slots + 7) / 8] = {};

    constexpr void set(uint8_t i, bool mark) {
      if (mark) bytes[i / 8] |= 1 << (i % 8);
      else bytes[i / 8] &= ~(1 << (i % 8));
    }
    constexpr bool get(uint8_t i) const { return bytes[i / 8] & (1 << (i % 8)); }
  };

  /// @brief Doesn't need any memory.
  template <uint16_t slots>
  struct Markers<false, slots> {
    constexpr void set(uint8_t, bool) {}
    constexpr bool get(uint8_t) const { return false; }
  };
}

namespace alibvr {

/**
 * @brief A ring buffer for up to buffer_size bytes.
 *
 * head is only modified by push() and tail is only modified by pop().
 * To be able to distinguish a full from an empty buffer without another
 * variable, one byte of the internal memory is always unused.
 *
 * @tparam buffer_size The maximum number of bytes in the buffer (0 - 255).
 * @tparam config The settings.  For instance
 *         `Buffer<16, {.overwrite_if_full = true}>`.
 **/
template <uint8_t buffer_size, buffer::Config config = {}>
class Buffer {
private:
  static constexpr uint16_t slots = uint16_t(buffer_size) + 1;

  // [cpp_atomic]
  std::atomic<uint8_t> head{0};  // the next byte is written here
  std::atomic<uint8_t> tail{0};  // the oldest byte
  uint8_t data[slots] = {};
  // [cpp_atomic]
  // [cpp_no_unique_address]
  [[no_unique_address]] buffer::Markers<config.markers, slots> markers = {};
  // [cpp_no_unique_address]

  static constexpr uint8_t next(uint8_t i) {
    return i == slots - 1 ? 0 : i + 1;
  }

  uint8_t _pop(bool& marked) {
    const uint8_t t = tail.load(std::memory_order_acquire);
    if (t == head.load(std::memory_order_acquire)) {
      marked = false;
      return 0;
    }
    const uint8_t c = data[t];
    marked = markers.get(t);
    tail.store(next(t), std::memory_order_release);
    return c;
  }

  void _clear() { tail.store(head.load(std::memory_order_acquire), std::memory_order_release); }

public:
  constexpr Buffer() = default;

  /// @brief Returns false if the byte was ignored, because the buffer is full.
  bool push(uint8_t c, bool mark = false) {
    const uint8_t h = head.load(std::memory_order_acquire);
    const uint8_t new_head = next(h);
    if (new_head == tail.load(std::memory_order_acquire)) {
      if constexpr (config.overwrite_if_full) {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
          // pop() might have been faster
          if (new_head == tail.load(std::memory_order_relaxed)) {
            tail.store(next(new_head), std::memory_order_relaxed);
          }
        }
      } else {
        return false;
      }
    }
    // [cpp_release]
    data[h] = c;
    markers.set(h, mark);
    // Everything written before this store is visible to an irq handler
    // which can see the new value.
    head.store(new_head, std::memory_order_release);
    // [cpp_release]
    return true;
  }

  /// @brief Returns 0 if the buffer is empty.
  uint8_t pop(bool& marked) {
    if constexpr (config.overwrite_if_full) {
      // push() may modify tail as well.
      uint8_t c = 0;
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        c = _pop(marked);
      }
      return c;
    } else {
      return _pop(marked);
    }
  }

  /// @brief Returns 0 if the buffer is empty.
  uint8_t pop() {
    bool dummy;
    return pop(dummy);
  }

  uint8_t length() const {
    const uint8_t h = head.load(std::memory_order_acquire);
    const uint8_t t = tail.load(std::memory_order_acquire);
    return h >= t ? h - t : h + slots - t;
  }

  bool is_empty() const { return head.load(std::memory_order_acquire) == tail.load(std::memory_order_acquire); }

  bool is_full() const { return next(head.load(std::memory_order_acquire)) == tail.load(std::memory_order_acquire); }

  /// @brief Removes everything.  Has the same restrictions as pop().
  void clear() {
    if constexpr (config.overwrite_if_full) {
      // push() may modify tail as well.
      ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { _clear(); }
    } else {
      _clear();
    }
  }
};

/// @brief A buffer without any memory, which is empty and full.
template <buffer::Config config>
class Buffer<0, config> {
public:
  constexpr Buffer() = default;
  bool push(uint8_t, bool = false) { return false; }
  uint8_t pop() { return 0; }
  uint8_t pop(bool& marked) { marked = false; return 0; }
  uint8_t length() const { return 0; }
  bool is_empty() const { return true; }
  bool is_full() const { return true; }
  void clear() {}
};


/**
 * @brief A Buffer with only static functions.
 *
 * @tparam unique_id A type.  Every unique_id has its own buffer.
 **/
template <uint8_t buffer_size, typename unique_id, buffer::Config config = {}>
class Static_Buffer {
private:
  // [cpp_constinit]
  static inline constinit Buffer<buffer_size, config> buffer;
  // [cpp_constinit]

public:
  static bool push(uint8_t c, bool marked = false) { return buffer.push(c, marked); }
  static uint8_t pop() { return buffer.pop(); }
  static uint8_t pop(bool& marked) { return buffer.pop(marked); }
  static uint8_t length() { return buffer.length(); }
  static bool is_empty() { return buffer.is_empty(); }
  static bool is_full() { return buffer.is_full(); }
  static void clear() { buffer.clear(); }
};

}
