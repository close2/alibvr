# Ports

Avr Atmegas access and control pins through registers. The registers
are 8 bit wide and up to 8 pins are therefore controlled with every
register.

- The DDR registers controls the data directions.
- The PORT registers the output or the pull up resistors.
- The PIN registers toggle the output or are used to read values from pins.


All pin selections in this library are done using `typedef`s.  See below
for an example.

`DDR`, `PORT` and `PIN` of every pin may be accessed through the static
fields `::DDR`, `::PORT` and `::PIN` on those `typedef`s.

Data direction and pull-up resistor may also be set using enums.  (Note that
the compiler is able to verify that a data direction enum is only used on
register DDR!  Macros would not be able to do so.)

The `ports` namespace also provides some helper functions to
efficiently assign multiple values.


## Doxygen documentation

The ports subsystem is documented in the:
[namespace ports](http://close2.github.io/alibvr/doxygen/html/namespacealibvr_1_1ports.html)


## `typedef`s

The pin layout is compatible to arduino / arduino lite.

Prefix names in the following graph with `PIN_` to get
provided `typedef`s.  Example: `B5` → `PIN_B5`, `8` → `PIN_8`

```
                                 ┏━u━┓
                     C6    DIP_1 ┃   ┃ DIP_28   19   C5   ADC5   SCL
RXD              0   D0    DIP_2 ┃   ┃ DIP_27   18   C4   ADC4   SDA
TXD              1   D1    DIP_3 ┃   ┃ DIP_26   17   C3   ADC3
        INT0     2   D2    DIP_4 ┃   ┃ DIP_25   16   C2   ADC2
OC2B    INT1     3   D3    DIP_5 ┃   ┃ DIP_24   15   C1   ADC1
XCK     T0       4   D4    DIP_6 ┃   ┃ DIP_23   14   C0   ADC0
                             VCC ┃   ┃ GND
                             GND ┃   ┃ AREF
XTAL1   TOSC1   20   B6    DIP_9 ┃   ┃ AVCC
XTAL2   TOSC2   21   B7   DIP_10 ┃   ┃ DIP_19   13   B5   SCK
T1      OC0B     5   D5   DIP_11 ┃   ┃ DIP_18   12   B4   MISO
AIN0    OC0A     6   D6   DIP_12 ┃   ┃ DIP_17   11   B3   MOSI   OC2A
AIN1             7   D7   DIP_13 ┃   ┃ DIP_16   10   B2   SS     OC1B
ICP1    CLKO     8   B0   DIP_14 ┃   ┃ DIP_15    9   B1          OC1A
                                 ┗━━━┛
```

Pins `VCC`, `GND`, `AREF` and `AVCC` are only for documentation
and don't provide `typedef`s.


## Setting or reading single DDR, PORT or PIN bits:

<!-- snippet: doc/code/src/ports_simple1.cpp ports_ddr_port_pin -->
```C++
typedef PIN_C2 Pin_In;   // Give PIN_C2 a meaningful name.

// Use your favorite way of setting DDR of pin C2:
Pin_In::DDR = 0;         // PIN_C2::DDR = 0; would work as well.
Pin_In::DDR = alibvr::ports::DataDirection::Read;  // Use the (safer) provided enum.
Pin_In::setDD(alibvr::ports::DataDirection::Read); // Equivalent to the previous line.

Pin_In::setToInput(alibvr::ports::PullUp::HighZ);  // Sets DDR and then PORT (pullup).

bool i = Pin_In::PIN;    // Read a value.
```
<!-- end snippet -->


## Assigning / Reading multiple DDR, PORT or PIN bits in an optimized way:

<!-- snippet: doc/code/src/ports_1.cpp ports_assignment -->
```C++
// Set the DDR bit on different pins.  The last pin is bit 0:
//   assign bit        6       5       4           3       2       1       0
set_pins<IOReg::DDRx, PIN_B1, PIN_D2, PIN_UNUSED, PIN_D4, PIN_D5, PIN_D3, PIN_D7>(0b1101000);

uint8_t x1 = get_pins<IOReg::DDRx,
                      PIN_B1, PIN_D2, PIN_UNUSED, PIN_D4, PIN_D5, PIN_D3, PIN_D7>();
// Returns 0b1101000 if called after the previous set_pins.
// Unused pins are read as 0.

// Specify which bit should be assigned to which pin:
set_bits<IOReg::DDRx,
         Bit<PIN_D7, 0>, // extract bit 0 and assign to PIN_D7
         Bit<PIN_D3, 1>, // extract bit 1 and assign to PIN_D3
         Bit<PIN_B1, 6>,
         Bit<PIN_D2, 5>,
         Bit<PIN_D4, 3>,
         Bit<PIN_D5, 2>>(0b1101000);
// Equivalent to previous set_pins instruction.

// Specify which bit in returned value is which pin:
uint8_t x2 = get_bits<IOReg::DDRx,
                      Bit<PIN_D7, 0>,
                      Bit<PIN_D3, 1>,
                      Bit<PIN_B1, 6>,
                      Bit<PIN_D2, 5>,
                      Bit<PIN_D4, 3>,
                      Bit<PIN_D5, 2>>();
// Equivalent to previous get_pins instruction.

// Toggle PIN_D3 and PIN_D1.  PIN_B1 and PIN_D2 are not modified.
set_pins<IOReg::PINx, PIN_B1, PIN_D3, PIN_D2, PIN_D1>(0b0101);
```
<!-- end snippet -->


Up to 8 pins are possible, on any port.  Pins with the same distance between
the bit in your value and the bit in the register are moved together.  Try to
use adjacent pins in the same order.

Pins on the same port change at the same time.  Different ports are written one
after the other.  Irqs are not disabled:  if an irq handler modifies other pins
of the same port, use an `ATOMIC_BLOCK`.


## Enums:

```C++
enum class DataDirection {
  Read = 0,  Input = Read,   In = Read,
  Write = 1, Output = Write, Out = Write
};
```

```C++
enum class PullUp {
  Off = 0, HighZ = Off,
  On = 1
};
```

```C++
enum class IOReg {
  DDRx, PORTx, PINx
};
```


## Complete examples:

Turn on an Led on pin C2.

<!-- snippet: doc/code/src/example_led.cpp led_ex -->
```C++
typedef PIN_C2 Led;

Led::DDR = alibvr::ports::DataDirection::Output;   // Put Led pin into output mode.
Led::PORT = 1;  // Set Led pin output to high. (I.e. turn it on.)
```
<!-- end snippet -->

An assignment to a single `PORT` or `DDR` bit is always one `sbi` or `cbi` instruction, also
without optimization.  An irq handler which changes other pins of the same port can't
interrupt it.  (`set_pins` and `set_bits` need several instructions.)


## What was tested?

Everything on this page was tested in the simulator:  all values for pins on several ports, and an
irq handler which uses the same port as the main program.  Nothing has been tested on a real
avr yet.
