#pragma once

#include <stdint.h>
#include <avr/sfr_defs.h>
#include <avr/io.h>

#include "internal/config.h"
#include "internal/meta.h"


/**
 * @file
 * 
 * @brief Avr Atmegas access and control pins through registers.
 *        The registers are 8 bit wide and up to 8 pins are therefore
 *        controlled with every register.
 * 
 * * The DDR registers controls the data directions.  
 * * The PORT registers the output or the pull up resistors.  
 * * The PIN registers toggle the output or are used to read
 *   values from pins.
 * 
 * All pin selections in this library are done using `typedef`s.
 * See below for an example.
 * 
 * The pin layout is compatible to arduino / arduino lite.
 * 
 * Prefix names in the following graph with `PIN_` to get
 * provided `typedef`s.  Example: `B5` becomes `PIN_B5`, `8` becomes `PIN_8`
 * 
 * ```
 *                                  ┏━u━┓
 *                      C6    DIP_1 ┃   ┃ DIP_28   19   C5   ADC5   SCL
 * RXD              0   D0    DIP_2 ┃   ┃ DIP_27   18   C4   ADC4   SDA
 * TXD              1   D1    DIP_3 ┃   ┃ DIP_26   17   C3   ADC3
 *         INT0     2   D2    DIP_4 ┃   ┃ DIP_25   16   C2   ADC2
 * OC2B    INT1     3   D3    DIP_5 ┃   ┃ DIP_24   15   C1   ADC1
 * XCK     T0       4   D4    DIP_6 ┃   ┃ DIP_23   14   C0   ADC0
 *                              VCC ┃   ┃ GND
 *                              GND ┃   ┃ AREF
 * XTAL1   TOSC1   20   B6    DIP_9 ┃   ┃ AVCC
 * XTAL2   TOSC2   21   B7   DIP_10 ┃   ┃ DIP_19   13   B5   SCK
 * T1      OC0B     5   D5   DIP_11 ┃   ┃ DIP_18   12   B4   MISO
 * AIN0    OC0A     6   D6   DIP_12 ┃   ┃ DIP_17   11   B3   MOSI   OC2A
 * AIN1             7   D7   DIP_13 ┃   ┃ DIP_16   10   B2   SS     OC1B
 * ICP1    CLKO     8   B0   DIP_14 ┃   ┃ DIP_15    9   B1          OC1A
 *                                  ┗━━━┛
 * ```
 **/


/**
 * @brief ports related code is in this namespace.
 **/
namespace alibvr::ports {
  
  /**
   * @brief Used in pin `typedef`s to specify the port of a pin.
   * 
   * Probably only useful internally.
   **/
  enum class Port {
    B,
    C,
    D
  };
  
  /**
   * @brief Used as template argument to specify on which register some
   * function should be applied to.
   **/
  enum class IOReg {
    DDRx,
    PORTx,
    PINx
  };
  
  /**
   * @brief Type safe enum for DataDirection.
   * 
   * When using this enum the compiler can verify that the correct
   * register is used (i.e. casts to and from this enum are only
   * implemented on the Pin::DDR variable.)
   * 
   * @see Pin::DDR
   **/
  enum class DataDirection {
    Read = 0,
    Write = 1,
    Input = Read,
    Output = Write,
    In = Read,
    Out = Write
  };
  
  /**
   * @brief Type safe enum for the internal Pull Up resistor.
   * 
   * @see Pin::PORT
   * 
   * When using this enum the compiler can verify that the correct
   * register is used (i.e. casts to and from this enum are only
   * implemented on the Pin::PORT variable.)
   **/
  enum class PullUp {
    Off = 0,
    On = 1,
    HighZ = Off
  };
  
  /**
   * @brief Returns a reference to one of the 9 registers.
   **/
  // [cpp_reg]
  template <Port port, IOReg io>
  inline volatile uint8_t& _reg() {
    if constexpr (io == IOReg::DDRx) {
      if constexpr (port == Port::B) return DDRB;
      else if constexpr (port == Port::C) return DDRC;
      else return DDRD;
    } else if constexpr (io == IOReg::PORTx) {
      if constexpr (port == Port::B) return PORTB;
      else if constexpr (port == Port::C) return PORTC;
      else return PORTD;
    } else {
      if constexpr (port == Port::B) return PINB;
      else if constexpr (port == Port::C) return PINC;
      else return PIND;
    }
  }
  // [cpp_reg]
  
  /// @brief The address of the same register, for the instructions `sbi` and `cbi`.
  template <Port port, IOReg io>
  consteval uint8_t _io_address() {
    // PINB, DDRB, PORTB, PINC, DDRC,...
    return 0x03 + 3 * static_cast<uint8_t>(port) +
           (io == IOReg::PINx ? 0 : io == IOReg::DDRx ? 1 : 2);
  }
  
  
  /**
   * @brief One bit of a DDRx, PORTx or PINx register, which can be used as
   * if it was a `bool` variable.
   * 
   * This class is empty.  It only provides the operators for Pin::DDR,
   * Pin::PORT and Pin::PIN.
   * 
   * Operators for enum DataDirection and enum PullUp only exist, when they
   * make sense for the register.
   **/
  template <Port port, int8_t bit, IOReg io>
  struct _IoBit {
    static_assert(bit >= 0 && bit < 8, "PIN_UNUSED can't be read or written.");
    
    operator bool() const {
      return _reg<port, io>() & _BV(bit);
    }
    
    operator DataDirection() const requires (io == IOReg::DDRx) {
      return static_cast<DataDirection>(bool(*this));
    }
    
    operator PullUp() const requires (io == IOReg::PORTx) {
      return static_cast<PullUp>(bool(*this));
    }
    
    // [cpp_io_bit]
    const _IoBit& operator=(bool value) const {
      if constexpr (io == IOReg::PINx) {
        // Writing 1 to a PINx bit toggles the output, writing 0 does nothing.
        // Must not be |=, which would toggle all pins which are currently high.
        if (value) _reg<port, io>() = _BV(bit);
      } else {
        // `reg |= _BV(bit);` is the same instruction, but only with -Os, -O1,...
        // Otherwise it consists of 3 instructions, and changes made by an irq handler
        // in between would be lost.
        if (value) asm volatile("sbi %0, %1" :: "I" (_io_address<port, io>()), "I" (bit));
        else asm volatile("cbi %0, %1" :: "I" (_io_address<port, io>()), "I" (bit));
      }
      return *this;
    }
    // [cpp_io_bit]
    
    const _IoBit& operator=(DataDirection value) const requires (io == IOReg::DDRx) {
      return *this = static_cast<bool>(value);
    }
    
    const _IoBit& operator=(PullUp value) const requires (io == IOReg::PORTx) {
      return *this = static_cast<bool>(value);
    }
    
    // `Led1::PORT = Led2::PORT;` copies the value of the bit.
    template <Port port2, int8_t bit2, IOReg io2>
    const _IoBit& operator=(const _IoBit<port2, bit2, io2>& other) const {
      return *this = bool(other);
    }
    const _IoBit& operator=(const _IoBit& other) const {
      return *this = bool(other);
    }
    
    constexpr _IoBit() = default;
    _IoBit(const _IoBit&) = delete;
  };
  
  
  /**
   * @brief Every pin of the IC is defined using the template arguments
   * `Port p` and `int8_t b` using `typedef`s of this class.
   * 
   * The port (enum Port) and the bit (inside the control registers) is
   * provided through static variables.
   * 
   * Example: `if (aPinTypedef::port == Port::B) ...`
   * 
   * In addition reading or setting the value of a pin is simplified
   * through #DDR #PORT and #PIN which behave like `bool` variables.
   * 
   * Using those static members (#DDR, #PORT or #PIN) liberates you from
   * writing bit operations.  If your pin is for instance B2, a typical
   * way to  set the DDR value of the pin to 0 would have been:
   * `DDRB &= ~(_BV(2));`
   * 
   * The exact same thing may now be done by writing:
   * `PIN_B2::DDR = 0;`
   * 
   * When using the enums #DataDirection or #PullUp the compiler
   * verifies that the enum is used for the correct register.
   * 
   * The compiler does however not verify that you are in the correct
   * "mode".  Calling setPullUp() when the pin is in output mode will
   * change the output!  You would need to switch to input first
   * (`DDR = DataDirection::Input;`).
   * 
   * Setting one bit is a single instruction (`sbi` or `cbi`) and can't be
   * interrupted.  An irq handler may therefore change other pins of the same port.
   **/
  template <Port p, int8_t b>
  struct Pin {
    
    /// @brief The port name (enum Port) of this pin.
    /// 
    /// Simply exposes the template argument.
    static constexpr Port port = p;
    
    /// @brief The bit position (0-7) inside the DDRx, PORTx or PINx
    /// register.
    ///
    /// Simply exposes the template argument.
    static constexpr int8_t bit = b;
    
    /// @brief Simplified access to the DDR value of this pin.
    ///
    /// Allows you to read and write the DDR value for this bit as if every
    /// bit had its own `bool`.
    ///
    /// Reading and writing enum #DataDirection is also possible and
    /// prevents accidental use of an incorrect register.
    /// 
    /// Examples:
    ///
    /// * `PIN_C3::DDR = DataDirection::Input;`
    /// * `bool currentDDR = PIN_C3::DDR;`
    /// * `DataDirection currentDDR2 = PIN_C3::DDR;`
    static constexpr _IoBit<p, b, IOReg::DDRx> DDR{};
    
    /// @brief Simplified access to the PORT value of this pin.
    ///
    /// Allows you to read and write the PORT value for this bit as if every
    /// bit had its own `bool`.
    ///
    /// Reading and writing enum #PullUp is also possible and prevents
    /// accidental use of an incorrect register.
    ///
    /// Examples:
    ///
    /// * `PIN_ADC4::PORT = 1;`
    /// * `bool currentPort = PIN_ADC4::PORT;`
    /// * `PullUp currentPullUp = PIN_ADC4::PORT;`
    /// * `PIN_C3::PORT = PullUp::HighZ;`
    static constexpr _IoBit<p, b, IOReg::PORTx> PORT{};
    
    /// @brief Simplified access to the PIN value of this pin.
    ///
    /// Reading returns `true` if the input is high.  Writing `1` toggles
    /// PORT.  (Writing `0` does nothing.)
    ///
    /// Examples:
    ///
    /// * `PIN_C3::PIN = 1; // equivalent to: PIN_C3::PORT = ! PIN_C3::PORT;`
    /// * `bool input = PIN_C3::PIN;`
    static constexpr _IoBit<p, b, IOReg::PINx> PIN{};
    
    /// @brief Equivalent to `DDR = dd;`.
    static void setDD(DataDirection dd) { DDR = dd; }
    
    /// @brief Returns either DataDirection::Input or DataDirection::Output.
    static DataDirection getDD() { return DDR; }
    
    /// @brief Equivalent to `PORT = pullUp;`.
    static void setPullUp(PullUp pullUp) { PORT = pullUp; }
    
    /// @brief Returns either PullUp::Off or PullUp::On.
    static PullUp getPullUp() { return PORT; }
    
    /// @brief Equivalent to first setting the data direction
    /// `DDR = DataDirection::Input;` followed by setting the pull up
    /// resistor: `PORT = pullup;`.
    static void setToInput(PullUp pullUp) {
      setDD(DataDirection::Input);
      setPullUp(pullUp);
    }
    
    /// @brief Equivalent to `PIN = 1;` which toggles the output if
    /// pin is in output mode or the internal pullup register in input
    /// mode.
    static void toggle() { PIN = 1; }
  };
  
  /// @brief Placeholder for a bit, which isn't connected to a pin.
  template <Port p>
  struct Pin<p, -1> {
    static constexpr Port port = p;
    static constexpr int8_t bit = -1;
  };
}


typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, -1> PIN_UNUSED;

typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 0 > PIN_0 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 1 > PIN_1 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 2 > PIN_2 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 3 > PIN_3 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 4 > PIN_4 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 5 > PIN_5 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 6 > PIN_6 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::D, 7 > PIN_7 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 0 > PIN_8 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 1 > PIN_9 ;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 2 > PIN_10;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 3 > PIN_11;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 4 > PIN_12;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 5 > PIN_13;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::C, 0 > PIN_14;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::C, 1 > PIN_15;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::C, 2 > PIN_16;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::C, 3 > PIN_17;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::C, 4 > PIN_18;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::C, 5 > PIN_19;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 6 > PIN_20;
typedef struct alibvr::ports::Pin<alibvr::ports::Port::B, 7 > PIN_21;

typedef struct alibvr::ports::Pin<alibvr::ports::Port::C, 6 > PIN_DIP_1;
typedef PIN_0  PIN_DIP_2 ;
typedef PIN_1  PIN_DIP_3 ;
typedef PIN_2  PIN_DIP_4 ;
typedef PIN_3  PIN_DIP_5 ;
typedef PIN_4  PIN_DIP_6 ;
typedef PIN_20 PIN_DIP_9 ;
typedef PIN_21 PIN_DIP_10;
typedef PIN_5  PIN_DIP_11;
typedef PIN_6  PIN_DIP_12;
typedef PIN_7  PIN_DIP_13;
typedef PIN_8  PIN_DIP_14;
typedef PIN_9  PIN_DIP_15;
typedef PIN_10 PIN_DIP_16;
typedef PIN_11 PIN_DIP_17;
typedef PIN_12 PIN_DIP_18;
typedef PIN_13 PIN_DIP_19;
typedef PIN_14 PIN_DIP_23;
typedef PIN_15 PIN_DIP_24;
typedef PIN_16 PIN_DIP_25;
typedef PIN_17 PIN_DIP_26;
typedef PIN_18 PIN_DIP_27;
typedef PIN_19 PIN_DIP_28;

// ===========================
// USART
typedef PIN_DIP_2  PIN_RXD;
typedef PIN_DIP_3  PIN_TXD;
typedef PIN_DIP_6  PIN_XCK; // USART external clock

// Oscillators
// Chip clock Oscillator
typedef PIN_DIP_9  PIN_XTAL1;
typedef PIN_DIP_10 PIN_XTAL2;
// Timer Oscillator
typedef PIN_DIP_9  PIN_TOSC1;
typedef PIN_DIP_10 PIN_TOSC2;

// System clock
typedef PIN_DIP_14 PIN_CLKO; // Clock output

// SPI
typedef PIN_DIP_17 PIN_MOSI;
typedef PIN_DIP_18 PIN_MISO;
typedef PIN_DIP_16 PIN_SS; // SS' !
typedef PIN_DIP_19 PIN_SCK;

// TWI
typedef PIN_DIP_28 PIN_SCL; // 2 wire Serial Interface Clock
typedef PIN_DIP_27 PIN_SDA; // 2 wire Serial Data

// Timer/Counter
// Timer0
typedef PIN_DIP_6  PIN_T0;   // Counter source
typedef PIN_DIP_11 PIN_OC0B; // Output compare match
typedef PIN_DIP_12 PIN_OC0A;

// Timer1
typedef PIN_DIP_11 PIN_T1;   // Counter source
typedef PIN_DIP_15 PIN_OC1A; // Output compare match
typedef PIN_DIP_16 PIN_OC1B;
typedef PIN_DIP_14 PIN_ICP1; // Input capture pin

// Timer2
typedef PIN_DIP_17 PIN_OC2A; // Output compare match
typedef PIN_DIP_5  PIN_OC2B;

// ADC
typedef PIN_DIP_23 PIN_ADC0;
typedef PIN_DIP_24 PIN_ADC1;
typedef PIN_DIP_25 PIN_ADC2;
typedef PIN_DIP_26 PIN_ADC3;
typedef PIN_DIP_27 PIN_ADC4;
typedef PIN_DIP_28 PIN_ADC5;

typedef PIN_DIP_12 PIN_AIN0; // Analog comparator positive input
typedef PIN_DIP_13 PIN_AIN1; // Analog comparator negative input

// External interrupt sources
typedef PIN_DIP_4  PIN_INT0;
typedef PIN_DIP_5  PIN_INT1;
// ===========================

typedef PIN_DIP_14 PIN_B0;
typedef PIN_DIP_15 PIN_B1;
typedef PIN_DIP_16 PIN_B2;
typedef PIN_DIP_17 PIN_B3;
typedef PIN_DIP_18 PIN_B4;
typedef PIN_DIP_19 PIN_B5;
typedef PIN_DIP_9  PIN_B6;
typedef PIN_DIP_10 PIN_B7;

typedef PIN_DIP_23 PIN_C0;
typedef PIN_DIP_24 PIN_C1;
typedef PIN_DIP_25 PIN_C2;
typedef PIN_DIP_26 PIN_C3;
typedef PIN_DIP_27 PIN_C4;
typedef PIN_DIP_28 PIN_C5;
typedef PIN_DIP_1  PIN_C6;

typedef PIN_DIP_2  PIN_D0;
typedef PIN_DIP_3  PIN_D1;
typedef PIN_DIP_4  PIN_D2;
typedef PIN_DIP_5  PIN_D3;
typedef PIN_DIP_6  PIN_D4;
typedef PIN_DIP_11 PIN_D5;
typedef PIN_DIP_12 PIN_D6;
typedef PIN_DIP_13 PIN_D7;


namespace alibvr::ports {
  
  /// @brief Every type with a `port` and a `bit`.  I.e. all PIN_* `typedef`s.
  // [cpp_pin_concept]
  template <typename T>
  concept IsPin = requires {
    requires std::same_as<decltype(T::port), const Port>;
    requires T::bit < 8;
  };
  // [cpp_pin_concept]
  
  /**
   * @brief A pin as a value.
   * 
   * Pins are types.  Settings (`Config`) consist of values.  Every pin is
   * converted automatically: `.enable = PIN_C4()`.
   * 
   * Use PinOf to get the type again.
   **/
  // [cpp_any_pin]
  struct AnyPin {
    Port port = Port::B;
    int8_t bit = -1;  // no pin
  
    constexpr AnyPin() = default;
    template <IsPin P>
    constexpr AnyPin(P) : port(P::port), bit(P::bit) {}
  };
  
  /// @brief The type of an AnyPin.  `PinOf<PIN_C4()>` is PIN_C4.
  template <AnyPin pin>
  using PinOf = Pin<pin.port, pin.bit>;
  // [cpp_any_pin]
  
  /**
   * @brief Connects a pin with a bit of a value.  See set_bits() and
   * get_bits().
   * 
   * @tparam P The pin.
   * @tparam value_bit The bit position (0-7) in the value.
   **/
  template <IsPin P, uint8_t value_bit>
  struct Bit {
    static_assert(value_bit < 8, "Values have 8 bits.  The position must be 0-7.");
    typedef P pin;
    static constexpr uint8_t position = value_bit;
  };
  
  /**
   * @brief Calculates at compile time how the bits of a value must be moved
   * to get the bits of a register.
   * 
   * Bits which are moved by the same distance are handled together.  For
   * instance assigning 4 bits to D7, D6, D5, D4 only requires one shift.
   **/
  template <typename... Bits>
  struct _Mapping {
    /// @brief The bits of the port register, which are used.
    // [cpp_consteval_mask]
    template <Port port>
    static consteval uint8_t port_mask() {
      return ((Bits::pin::port == port && Bits::pin::bit >= 0 ? _BV(Bits::pin::bit) : 0) | ... | 0);
    }
    // [cpp_consteval_mask]
    
    /// @brief The bits of the value, which must be shifted by `distance`.
    template <Port port, int8_t distance>
    static consteval uint8_t shift_mask() {
      return ((Bits::pin::port == port && Bits::pin::bit >= 0 &&
               Bits::pin::bit - Bits::position == distance ? _BV(Bits::position) : 0) | ... | 0);
    }
    
    /// @brief If no pin is used twice, the sum and the bitwise or are equal.
    template <Port port>
    static consteval bool is_unique() {
      return ((Bits::pin::port == port && Bits::pin::bit >= 0 ? _BV(Bits::pin::bit) : 0) + ... + 0)
             == port_mask<port>();
    }
    static_assert(is_unique<Port::B>() && is_unique<Port::C>() && is_unique<Port::D>(),
                  "The same pin is used more than once.");
    
    static constexpr std::make_index_sequence<15> all_distances{};  // -7 to 7
    
    // [cpp_fold_lambda]
    template <Port port, unsigned... I>
    static uint8_t to_port(uint8_t value, std::index_sequence<I...>) {
      uint8_t result = 0;
      ([&] {
        constexpr int8_t distance = int8_t(I) - 7;
        constexpr uint8_t mask = shift_mask<port, distance>();
        if constexpr (mask == 0) return;
        else if constexpr (distance >= 0) result |= (value & mask) << distance;
        else result |= (value & mask) >> -distance;
      }(), ...);
      return result;
    }
    // [cpp_fold_lambda]
    
    template <Port port, unsigned... I>
    static uint8_t from_port(uint8_t reg, std::index_sequence<I...>) {
      uint8_t result = 0;
      ([&] {
        constexpr int8_t distance = int8_t(I) - 7;
        constexpr uint8_t mask = shift_mask<port, distance>();
        if constexpr (mask == 0) return;
        else if constexpr (distance >= 0) result |= (reg >> distance) & mask;
        else result |= (reg << -distance) & mask;
      }(), ...);
      return result;
    }
    
    template <Port port, IOReg io>
    static void write(uint8_t value) {
      constexpr uint8_t mask = port_mask<port>();
      if constexpr (mask != 0) {
        auto& reg = _reg<port, io>();
        const uint8_t bits = to_port<port>(value, all_distances);
        // 0 has no effect on PINx.  The other pins don't have to be read.
        if constexpr (io == IOReg::PINx || mask == 0xFF) reg = bits;
        else reg = (reg & uint8_t(~mask)) | bits;
      }
    }
    
    template <Port port, IOReg io>
    static uint8_t read() {
      if constexpr (port_mask<port>() == 0) return 0;
      else return from_port<port>(_reg<port, io>(), all_distances);
    }
  };
  
  
  /**
   * @brief Assigns bits of @p value to pins.
   * 
   * Every pin is assigned exactly once.  The order of the pins is not
   * important.  Other pins are not modified.
   * 
   * If io is IOReg::PINx, pins with a 1 are toggled.
   * 
   * Pins on the same port change at the same time.  The compiler however
   * generates more than one instruction for every port:  if an irq handler
   * modifies other pins on the same port, you have to disable irqs.
   * (See `ATOMIC_BLOCK`.)
   * 
   * Example: assigns bit 1 to PIN_B3 and bit 6 to PIN_D7:
   * `set_bits<IOReg::PORTx, Bit<PIN_B3, 1>, Bit<PIN_D7, 6>>(value);`
   * 
   * @tparam io The register: IOReg::DDRx, IOReg::PORTx or IOReg::PINx.
   * @tparam Bits A list of Bit<pin, position in value>.
   **/
  template <IOReg io, typename... Bits>
  inline void set_bits(uint8_t value) {
    typedef _Mapping<Bits...> Mapping;
    Mapping::template write<Port::B, io>(value);
    Mapping::template write<Port::C, io>(value);
    Mapping::template write<Port::D, io>(value);
  }
  
  /**
   * @brief Reads pins and returns them as bits in a value.
   * 
   * Bits in the result, which aren't connected to a pin are 0.
   * 
   * See set_bits() for an explanation of the template arguments.
   **/
  template <IOReg io, typename... Bits>
  [[nodiscard]] inline uint8_t get_bits() {
    typedef _Mapping<Bits...> Mapping;
    return Mapping::template read<Port::B, io>() |
           Mapping::template read<Port::C, io>() |
           Mapping::template read<Port::D, io>();
  }
  
  template <IOReg io, typename... Pins, unsigned... I>
  inline void _set_pins(uint8_t value, std::index_sequence<I...>) {
    set_bits<io, Bit<Pins, sizeof...(Pins) - 1 - I>...>(value);
  }
  
  template <IOReg io, typename... Pins, unsigned... I>
  inline uint8_t _get_pins(std::index_sequence<I...>) {
    return get_bits<io, Bit<Pins, sizeof...(Pins) - 1 - I>...>();
  }
  
  /**
   * @brief Assigns the lowest bits of @p value to pins.
   * 
   * The pins are listed in the same order as you would write a binary
   * number:  the last pin is bit 0.
   * 
   * Use PIN_UNUSED to skip a bit.
   * 
   * Example: assigns bit 2 to PIN_B3, bit 1 to PIN_D7 and bit 0 to PIN_C1:
   * `set_pins<IOReg::PORTx, PIN_B3, PIN_D7, PIN_C1>(0b101);`
   * 
   * See set_bits() for more details.
   **/
  // [cpp_set_pins]
  template <IOReg io, IsPin... Pins>
    requires (sizeof...(Pins) <= 8)
  inline void set_pins(uint8_t value) {
    _set_pins<io, Pins...>(value, std::make_index_sequence<sizeof...(Pins)>());
  }
  // [cpp_set_pins]
  
  /**
   * @brief Reads pins and returns them as the lowest bits of a value.
   * 
   * See set_pins() for the order of the pins.  Bits of PIN_UNUSED are 0.
   **/
  template <IOReg io, IsPin... Pins>
    requires (sizeof...(Pins) <= 8)
  [[nodiscard]] inline uint8_t get_pins() {
    return _get_pins<io, Pins...>(std::make_index_sequence<sizeof...(Pins)>());
  }
}
