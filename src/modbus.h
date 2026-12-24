#pragma once

#include <stdint.h>
#include <util/atomic.h>

#include "clock.h"
#include "irqs.h"
#include "tasks.h"
#include "uart.h"
#include "internal/config.h"
#include "internal/f_cpu.h"
#include "internal/meta.h"

#include <optional>
#include <span>


/**
 * @file
 *
 * @brief Modbus slave (server) for the serial interface.
 *
 * @snippet{trimleft} example_modbus.cpp modbus_ex
 *
 * Supports RTU and ASCII with the functions 1 - 6, 15 and 16.
 *
 * The uart is controlled by irq handlers.  Requests are executed by
 * ALIBVR_EXEC_TASKS.
 **/


/**
 * @brief Modbus related code is in this namespace.
 **/
namespace alibvr::modbus {

  enum class Protocol : uint8_t { Rtu, Ascii };

  /// @brief All settings.
  // [modbus_config]
  struct Config {
    /// @brief The address of this slave: 1 - 247
    uint8_t address = 1;

    Protocol protocol = Protocol::Rtu;

    uint32_t baud = 19200;
    alibvr::uart::Parity parity = alibvr::uart::Parity::Even;
    /// @brief The specification demands 2 stop bits without parity, but nearly
    /// nobody does it.
    uint8_t stop_bits = 1;
    uint16_t max_baud_error = 25;  // in 1/1000

    /// @brief Switches the transmitter on (true) or off (false).  Necessary for
    /// RS485.
    void (*tx_active_task)(bool) = nullptr;

    /// @brief The size of the longest request and response in bytes.  256 is the
    /// maximum of the specification.  Every register needs 2 bytes, plus up to 9
    /// for everything else.
    uint16_t buffer = 256;
  };
  // [modbus_config]

  enum class Kind : uint8_t { Coil, DiscreteInput, Register, InputRegister };

  /// @brief The type and size of a variable or an array.  Count is 0 if it is
  /// a function.
  // [cpp_variable]
  template <typename T>
  struct _Variable {
    typedef void type;
    static constexpr uint16_t count = 0;
  };
  template <typename T>
    requires (!std::is_function_v<T>)
  struct _Variable<T*> {
    typedef T type;
    static constexpr uint16_t count = 1;
  };
  template <typename T, unsigned size>
  struct _Variable<T (*)[size]> {
    typedef T type;
    static constexpr uint16_t count = size;
  };
  // [cpp_variable]

  /**
   * @brief Connects addresses with a variable, an array or functions.
   *
   * See Register, InputRegister, Coil and DiscreteInput.
   **/
  template <Kind kind_, uint16_t first_address, auto get, auto set>
  struct _Data {
    static constexpr Kind kind = kind_;
    static constexpr uint16_t address = first_address;

  private:
    typedef _Variable<decltype(get)> Variable;
    static constexpr bool is_bit = kind == Kind::Coil || kind == Kind::DiscreteInput;
    typedef std::conditional_t<is_bit, bool, uint16_t> value_t;

    typedef typename Variable::type variable_t;

    static variable_t* pointer(uint16_t index) {
      if constexpr (requires { (*get)[0]; }) return &(*get)[index];
      else return get;
    }

    static consteval bool has_correct_type() {
      if constexpr (Variable::count == 0) {
        return requires { value_t(get()); };
      } else {
        typedef std::remove_cv_t<variable_t> T;
        return is_bit ? std::same_as<T, bool> : (std::integral<T> && sizeof(T) == 2);
      }
    }
    static_assert(has_correct_type(),
                  "Registers need an (u)int16_t, coils and inputs a bool: a pointer to a variable, "
                  "to an array, or a function which returns it.");

  public:
    static constexpr uint16_t count = Variable::count == 0 ? 1 : Variable::count;
    static_assert(uint32_t(first_address) + count <= 0x10000, "The last address is 65535.");

    static constexpr bool is_writable =
      !std::is_null_pointer_v<decltype(set)> ||
      (Variable::count != 0 && !std::is_const_v<variable_t>);

    static uint16_t read([[maybe_unused]] uint16_t index) {
      if constexpr (Variable::count == 0) {
        return value_t(get());
      } else {
        uint16_t value = 0;
        // It might be modified by an irq handler.
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) value = *pointer(index);
        return value;
      }
    }

    /// @brief Returns false if the value isn't allowed.
    static bool write([[maybe_unused]] uint16_t index, uint16_t value) {
      if constexpr (!std::is_null_pointer_v<decltype(set)>) {
        if constexpr (std::same_as<decltype(set(value_t(value))), bool>) return set(value_t(value));
        else set(value_t(value));
      } else {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) *pointer(index) = value;
      }
      return true;
    }
  };

  /**
   * @brief A register, which can be read and written by the master.
   *
   * @tparam address The address, starting with 0.
   * @tparam get Either a pointer to a variable or array, or a function
   * `uint16_t f()`.  An array has as many addresses as elements.
   * @tparam set Executed when the master writes: `void f(uint16_t)` or
   * `bool f(uint16_t)`.  The latter returns false to reject the value.
   **/
  template <uint16_t address, auto get, auto set = nullptr>
  using Register = _Data<Kind::Register, address, get, set>;

  /// @brief A register, which can only be read.  See Register.
  template <uint16_t address, auto get>
  using InputRegister = _Data<Kind::InputRegister, address, get, nullptr>;

  /// @brief A single bit, which can be read and written.  See Register, but
  /// with `bool` instead of `uint16_t`.
  template <uint16_t address, auto get, auto set = nullptr>
  using Coil = _Data<Kind::Coil, address, get, set>;

  /// @brief A single bit, which can only be read.
  template <uint16_t address, auto get>
  using DiscreteInput = _Data<Kind::DiscreteInput, address, get, nullptr>;


  /**
   * @brief The slave.  Has only static functions.
   *
   * Must be registered with ALIBVR_MODBUS.
   *
   * @tparam config The settings.  See Config.
   * @tparam Data A list of Register, InputRegister, Coil and DiscreteInput.
   **/
  template <Config config, typename... Data>
  class Slave {
    static constexpr bool is_rtu = config.protocol == Protocol::Rtu;
    static_assert(config.address >= 1 && config.address <= 247, "The address must be 1 - 247.");
    static_assert(config.buffer >= 16 && config.buffer <= 256, "buffer must be 16 - 256.");
    static_assert(config.baud >= 300, "The baud rate must be at least 300.");

    template <typename A, typename B>
    static consteval bool overlap() {
      return A::kind == B::kind && uint32_t(A::address) < uint32_t(B::address) + B::count &&
             uint32_t(B::address) < uint32_t(A::address) + A::count;
    }
    template <typename A>
    static consteval uint8_t overlaps() { return (overlap<A, Data>() + ... + 0); }
    static_assert(((overlaps<Data>() == 1) && ...), "The same address is used more than once.");

    enum class Exception : uint8_t { None = 0, IllegalFunction = 1, IllegalAddress = 2, IllegalValue = 3 };

    /// @brief Calls f with the Data and the index of an address.  Returns false
    /// if there is none.
    // [cpp_find]
    template <Kind kind>
    static bool find(uint16_t address, auto f) {
      return ([&] {
        if constexpr (Data::kind == kind) {
          const uint16_t index = address - Data::address;  // huge if it is smaller
          if (index < Data::count) return f.template operator()<Data>(index);
        }
        return false;
      }() || ...);
    }
    // [cpp_find]

    template <Kind kind, bool for_writing>
    static bool exist(uint16_t address, uint16_t count) {
      for (; count != 0; count--, address++) {
        if (!find<kind>(address, []<typename D>(uint16_t) { return D::is_writable || !for_writing; })) {
          return false;
        }
        // 65535 is the last address
        if (address == 0xFFFF && count != 1) return false;
      }
      return true;
    }

    template <Kind kind>
    static uint16_t read(uint16_t address) {
      uint16_t value = 0;
      find<kind>(address, [&]<typename D>(uint16_t index) { value = D::read(index); return true; });
      return value;
    }

    template <Kind kind>
    static bool write(uint16_t address, uint16_t value) {
      return find<kind>(address, [&]<typename D>(uint16_t index) {
        if constexpr (D::is_writable) return D::write(index, value);
        else return false;
      });
    }

    static uint16_t get_word(const uint8_t* bytes) { return bytes[0] << 8 | bytes[1]; }

    // All functions get the complete message (address, function, data) without
    // checksum.  `length` is the length of the request, and is replaced with the
    // length of the response.

    template <Kind kind>
    static Exception read_bits(uint8_t* message, uint16_t& length) {
      const uint16_t address = get_word(message + 2);
      const uint16_t count = get_word(message + 4);
      if (length != 6 || count == 0 || count > 2000) return Exception::IllegalValue;
      const uint8_t bytes = (count + 7) / 8;
      if (bytes + 3u + 2 > config.buffer) return Exception::IllegalValue;
      if (!exist<kind, false>(address, count)) return Exception::IllegalAddress;

      message[2] = bytes;
      for (uint8_t i = 0; i < bytes; i++) message[3 + i] = 0;
      for (uint16_t i = 0; i < count; i++) {
        if (read<kind>(address + i)) message[3 + i / 8] |= 1 << (i % 8);
      }
      length = 3 + bytes;
      return Exception::None;
    }

    template <Kind kind>
    static Exception read_registers(uint8_t* message, uint16_t& length) {
      const uint16_t address = get_word(message + 2);
      const uint16_t count = get_word(message + 4);
      if (length != 6 || count == 0 || count > 125) return Exception::IllegalValue;
      if (count * 2 + 3 + 2 > config.buffer) return Exception::IllegalValue;
      if (!exist<kind, false>(address, count)) return Exception::IllegalAddress;

      message[2] = count * 2;
      for (uint8_t i = 0; i < count; i++) {
        const uint16_t value = read<kind>(address + i);
        message[3 + 2 * i] = value >> 8;
        message[4 + 2 * i] = value;
      }
      length = 3 + 2 * count;
      return Exception::None;
    }

    template <Kind kind>
    static Exception write_one(const uint8_t* message, uint16_t length) {
      const uint16_t address = get_word(message + 2);
      const uint16_t value = get_word(message + 4);
      if (length != 6) return Exception::IllegalValue;
      if (kind == Kind::Coil && value != 0 && value != 0xFF00) return Exception::IllegalValue;
      if (!exist<kind, true>(address, 1)) return Exception::IllegalAddress;
      // The response is the same as the request.
      return write<kind>(address, value) ? Exception::None : Exception::IllegalValue;
    }

    template <Kind kind>
    static Exception write_many(const uint8_t* message, uint16_t& length) {
      constexpr bool is_bit = kind == Kind::Coil;
      if (length < 7) return Exception::IllegalValue;
      const uint16_t address = get_word(message + 2);
      const uint16_t count = get_word(message + 4);
      if (count == 0 || count > (is_bit ? 1968 : 123)) return Exception::IllegalValue;
      const uint8_t bytes = is_bit ? (count + 7) / 8 : count * 2;
      if (message[6] != bytes || length != 7u + bytes) return Exception::IllegalValue;
      if (!exist<kind, true>(address, count)) return Exception::IllegalAddress;

      const uint8_t* data = message + 7;
      for (uint16_t i = 0; i < count; i++) {
        const uint16_t value = is_bit ? bool(data[i / 8] & (1 << (i % 8))) : get_word(data + 2 * i);
        if (!write<kind>(address + i, value)) return Exception::IllegalValue;
      }
      length = 6;
      return Exception::None;
    }

    static Exception execute(uint8_t* message, uint16_t& length) {
      switch (message[1]) {
        case 1: return read_bits<Kind::Coil>(message, length);
        case 2: return read_bits<Kind::DiscreteInput>(message, length);
        case 3: return read_registers<Kind::Register>(message, length);
        case 4: return read_registers<Kind::InputRegister>(message, length);
        case 5: return write_one<Kind::Coil>(message, length);
        case 6: return write_one<Kind::Register>(message, length);
        case 15: return write_many<Kind::Coil>(message, length);
        case 16: return write_many<Kind::Register>(message, length);
        default: return Exception::IllegalFunction;
      }
    }

  public:
    /**
     * @brief Executes a request.  Only public for the tests.
     *
     * @param message Address, function and data without checksum.  Is replaced
     * with the response.
     * @param length The number of bytes.
     * @return The length of the response.  0 if there is none.
     **/
    static uint16_t _respond(uint8_t* message, uint16_t length) {
      const uint8_t address = message[0];
      if (length < 2 || (address != config.address && address != 0)) return 0;
      if (address == 0) {
        // Broadcast: only writing makes sense, and nobody must answer.
        const uint8_t function = message[1];
        if (function == 5 || function == 6 || function == 15 || function == 16) execute(message, length);
        return 0;
      }
      const Exception exception = execute(message, length);
      if (exception != Exception::None) {
        message[1] |= 0x80;
        message[2] = static_cast<uint8_t>(exception);
        length = 3;
      }
      return length;
    }

  private:
    enum class State : uint8_t {
      Idle,
      Receiving,
      /// @brief The message is complete (only Ascii) or being executed.  New
      /// bytes are ignored.
      Complete,
      Sending
    };
    static inline constinit volatile State state = State::Idle;
    static inline constinit uint8_t buffer[config.buffer] = {};
    static inline constinit volatile uint16_t length = 0;
    static inline constinit volatile bool is_broken = false;
    /// @brief When the last byte was received.  Only Rtu.
    ///
    /// 16 bits aren't enough, if the main program is busy for a longer time.
    static inline constinit volatile uint32_t last_byte = 0;
    /// @brief The next byte (Rtu) or character (Ascii) which is sent.
    static inline constinit uint16_t position = 0;
    /// @brief Half of a byte.  Only Ascii.
    static inline constinit uint8_t nibble = 0;
    static inline constinit bool is_second_nibble = false;

    /// @brief The silence after a message: 3.5 characters with 11 bits, but at
    /// least 1.75 ms.  In units of the clock, rounded up.
    static consteval uint16_t silence() {
      const uint32_t us = config.baud > 19200 ? 1750 : 38500000 / config.baud;
      return us * uint64_t(F_CPU) / (1000000 * uint64_t(alibvr::internal::clock_prescale::Prescale)) + 1;
    }

    static void store(uint8_t c) {
      const uint16_t l = length;
      if (l == config.buffer) {
        is_broken = true;
      } else {
        buffer[l] = c;
        length = l + 1;
      }
    }

    static void start_message() {
      length = 0;
      is_broken = false;
      is_second_nibble = false;
      state = State::Receiving;
    }

    static void on_byte(uint8_t c) {
      if (state > State::Receiving) return;
      if constexpr (is_rtu) {
        const uint32_t now = alibvr::clock::now<uint32_t>();
        // If the previous message hasn't been executed until now, it is too late.
        if (state == State::Idle || now - last_byte > silence()) start_message();
        last_byte = now;
        store(c);
      } else {
        c &= 0x7F;
        if (c == ':') {
          start_message();
        } else if (state == State::Receiving && c != '\r') {
          if (c == '\n') {
            state = is_second_nibble || is_broken ? State::Idle : State::Complete;
            return;
          }
          uint8_t digit = 0xFF;
          if (c >= '0' && c <= '9') digit = c - '0';
          else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
          if (digit == 0xFF) is_broken = true;
          if (is_second_nibble) store(nibble << 4 | digit);
          else nibble = digit;
          is_second_nibble = !is_second_nibble;
        }
      }
    }

    static void on_error(alibvr::uart::Error) {
      is_broken = true;
      if constexpr (is_rtu) last_byte = alibvr::clock::now<uint32_t>();
    }

    static char to_hex(uint8_t digit) { return digit < 10 ? '0' + digit : 'A' - 10 + digit; }

    /// @brief The irq handler of the uart needs the next byte.
    static std::optional<uint8_t> next_byte() {
      const uint16_t p = position++;
      if constexpr (is_rtu) {
        if (p < length) return buffer[p];
      } else {
        // The colon, two digits for every byte, and the end of the line
        if (p == 0) return ':';
        const uint16_t digit = p - 1;
        const uint16_t digits = 2 * length;
        if (digit < digits) {
          const uint8_t c = buffer[digit / 2];
          return to_hex(digit % 2 == 0 ? c >> 4 : c & 0xF);
        }
        if (digit == digits) return '\r';
        if (digit == digits + 1) return '\n';
      }
      state = State::Idle;
      return {};
    }

    static constexpr alibvr::uart::Config uart_config{
      .baud = config.baud,
      .data_bits = is_rtu ? 8 : 7,
      .parity = config.parity,
      .stop_bits = config.stop_bits,
      .rx_task = on_byte,
      .error_task = on_error,
      .tx_source = next_byte,
      .tx_active_task = config.tx_active_task,
      .max_baud_error = config.max_baud_error
    };

    static uint16_t crc(const uint8_t* bytes, uint16_t count) {
      uint16_t result = 0xFFFF;
      while (count--) {
        result ^= *bytes++;
        for (uint8_t bit = 0; bit < 8; bit++) {
          const bool carry = result & 1;
          result >>= 1;
          if (carry) result ^= 0xA001;
        }
      }
      return result;
    }

    /// @brief If the checksum is included the result is 0.
    static uint8_t sum(const uint8_t* bytes, uint16_t count) {
      uint8_t result = 0;
      while (count--) result += *bytes++;
      return result;
    }

    static void execute_message() {
      constexpr uint8_t checksum_length = is_rtu ? 2 : 1;
      const uint16_t received = length;
      uint16_t reply = 0;
      if (!is_broken && received >= 2 + checksum_length &&
          (is_rtu ? crc(buffer, received) == 0 : sum(buffer, received) == 0)) {
        reply = _respond(buffer, received - checksum_length);
      }
      if (reply == 0) {
        state = State::Idle;
        return;
      }
      if constexpr (is_rtu) {
        const uint16_t c = crc(buffer, reply);
        buffer[reply] = c;
        buffer[reply + 1] = c >> 8;
      } else {
        buffer[reply] = -sum(buffer, reply);
      }
      length = reply + checksum_length;
      position = 0;
      state = State::Sending;
      Uart::start_sending();
    }

  public:
    /// @brief The uart::Uart.
    typedef alibvr::uart::Uart<uart_config> Uart;

    /// @brief Starts the uart, and enables global irqs, unless
    /// `ALIBVR_NO_GLOBAL_IRQ` is defined.
    static void init() {
      state = State::Idle;
      Uart::init();
    }

    /// @brief Finishes the current answer, and turns the uart off.
    static void turn_off() {
      Uart::turn_off();
      state = State::Idle;
    }

    /// @brief The task, which is registered by ALIBVR_MODBUS.
    static void poll(uint8_t) {
      if constexpr (is_rtu) {
        // A message ends if nothing is received for some time.
        bool is_complete = false;
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
          if (state == State::Receiving &&
              alibvr::clock::now<uint32_t>() - last_byte > silence()) {
            state = State::Complete;
            is_complete = true;
          }
        }
        if (is_complete) execute_message();
      } else {
        if (state == State::Complete) {
          asm volatile("" ::: "memory");  // Don't use old values of the buffer.
          execute_message();
        }
      }
    }
  };
}

/**
 * @brief Registers a modbus::Slave.
 *
 * Must be used outside of functions, classes and namespaces, above
 * `ALIBVR_EXEC_TASKS()`.
 *
 * @param ... The Slave.  Usually the name of a `typedef`.
 **/
#define ALIBVR_MODBUS(...) \
  ALIBVR_UART(__VA_ARGS__::Uart); \
  ALIBVR_TASK(__VA_ARGS__::poll)
