# Types, memory and attributes

[← Overview](README.md)


## Templated conversion operators

`Clock` looks like a variable, but it has no value.  It is an empty object which
can be converted to `uint8_t`, `uint16_t`,...:

<!-- snippet: src/clock.h cpp_clock -->
```C++
struct _Clock {
  template <Tick T>
  operator T() const { return now<T>(); }
};

inline constexpr _Clock Clock{};
```
<!-- end snippet -->

The type of _your_ variable decides what happens:

```C++
uint8_t  a = Clock;  // operator uint8_t()  → now<uint8_t>()
uint32_t b = Clock;  // operator uint32_t() → now<uint32_t>()
int      c = Clock;  // error, because int isn't a Tick
```

Templated operators are possible since C++11, but there was no way to restrict
them to certain types without making them unreadable.  With the
[concept](templates.md#concepts) `Tick` one operator replaces four.

Don't use `auto now = Clock;`.  `now` would be another empty object, which
returns a different time whenever you use it.  Write `now<uint16_t>()` in this
case.


## Objects which clean up

An spi device must be selected before, and deselected after every transfer.  The
second part is easily forgotten, especially if there is a `return` in the middle
of a function.

A destructor is executed whenever a variable goes out of scope, no matter how.
`select()` returns an object which selects the device when it is created, and
deselects it when it is destroyed:

<!-- snippet: src/spi.h cpp_selection -->
```C++
class Selection {
  friend class Device;
  Selection() { SelectPin::PORT = 0; }

public:
  ~Selection() { SelectPin::PORT = 1; }
  Selection(const Selection&) = delete;
  Selection& operator=(const Selection&) = delete;
```
<!-- end snippet -->

This idea (called RAII) is as old as C++.  What is new:

* The object must not be copied: the device would be deselected twice.  Until
  C++14 a function couldn't `return` such an object without a move constructor.
  Since C++17 the object is directly created in the variable of the caller.  There
  is nothing to copy or to move.  ("Guaranteed copy elision")
* `[[nodiscard]]`: `Flash::select();` without a variable would immediately
  deselect the device.  This is now a warning.

The object has no members and is optimized away.  Only `cbi` and `sbi` are left.


## enum class

Not new (C++11), but important for this library:  a macro is only a number, but
`DataDirection::Out` has a type.  `PIN_B1::PORT = DataDirection::Out` is an
error, because it is the wrong register.

An `enum class` may define how it is stored.  The value of `ClockSelect` is the
prescaler, which doesn't fit into 8 bits:

```C++
enum class ClockSelect : uint16_t { ... Clock1024 = 1024, ... };
```

`using enum` (C++20) makes all names available without the name of the type.  It is only
valid inside of the function (or block):

<!-- snippet: src/onewire.h cpp_using_enum -->
```C++
[[gnu::always_inline]] static void pull_down() {
  using enum alibvr::ports::IOReg;
  if constexpr (config.internal_pull_up || config.parasite_power) set<PORTx, false>();
  set<DDRx, true>();
}
```
<!-- end snippet -->


## Comparing with `<=>`

A date is later than another one if the year is higher, or if the year is the same and the
month is higher, and so on.  In C++11 you had to write this for `<`, and then again for `<=`,
`>` and `>=`.  Since C++20 one line is enough:

```C++
struct DateTime {
  uint16_t year;
  uint8_t month;
  ...
  constexpr auto operator<=>(const DateTime&) const = default;
};
```

The compiler compares the members in the order in which they are written:  this is why the year
is the first one.  All six operators (also `==` and `!=`) are now available:

<!-- snippet: doc/code/src/ds3231_examples.cpp ds3231_spaceship -->
```C++
constexpr ds3231::DateTime new_year = {.year = 2027};
bool is_next_year(const ds3231::DateTime& now) { return now >= new_year; }
```
<!-- end snippet -->

If only `==` makes sense, use `bool operator==(const Address&) const = default;`
(`onewire.h`).  `<=>` needs the header `<compare>`.


## std::bit_cast

A clock value consists of the byte `TCNT0` and the overflow counter behind it.
How do you turn those bytes into an `uint32_t`?

The usual C solution is a `union`:  write one member and read another one.  In
C++ this is undefined behaviour.  gcc allows it, but the compiler may
never calculate it for a constant.  A pointer cast (`*(uint32_t*) bytes`) is
undefined as well, and here gcc really creates wrong code sometimes.

`std::bit_cast<T>(value)` creates a T with the same bytes.  Both types must have
the same size, or you get an error.  It is not a function call, and it needs no
instructions if the bytes are already in the correct registers:

```C++
struct { uint8_t counter; uint8_t overflows[sizeof(T) - 1]; } bytes;
...
const T units = std::bit_cast<T>(bytes);
```


### std::endian

If `std::bit_cast` creates an array of bytes, the order depends on the cpu.  avr-gcc
is little endian: the least significant byte is the first one.  Most sensors do
it the other way round.  C++20 has names for both, which are used as template
argument of `twi::Device`:

```C++
typedef twi::Device<Bus, 0x48, std::endian::little> Sensor;
```

`std::endian::native` is the order of the cpu.


## std::atomic

The ring buffer in `buffer.h` is used by an irq handler and the main program at
the same time.  There are two different problems:

1. **An irq in the middle of an access.**  An avr reads a `uint16_t` with two
   instructions.  An irq between them can modify the value.
2. **The order of instructions.**  The compiler may reorder memory accesses as
   long as your program can't notice it.  It doesn't know that an irq handler
   can.

`volatile` only solves a part of the second problem:  `volatile` accesses are not
reordered with other `volatile` accesses, but all others may still be moved.
This is a problem here:

<!-- snippet: src/buffer.h cpp_release -->
```C++
data[h] = c;
markers.set(h, mark);
// Everything written before this store is visible to an irq handler
// which can see the new value.
head.store(new_head, std::memory_order_release);
```
<!-- end snippet -->

If `head` was stored before `data[h]`, an irq handler could read a byte which
isn't there yet.  The two important words are:

* `memory_order_release` for a store:  everything I have written _before_ is
  visible for somebody who sees this value.
* `memory_order_acquire` for a load:  everything I read _afterwards_ is at
  least as new as this value.

You always need both, one on each side.

The avr has only one core, so this doesn't need special instructions.  It is
only a rule for the compiler.  Loading a `std::atomic<uint8_t>` is exactly one
`lds`, and storing it is one `sts`.

<!-- snippet: src/buffer.h cpp_atomic -->
```C++
std::atomic<uint8_t> head{0};  // the next byte is written here
std::atomic<uint8_t> tail{0};  // the oldest byte
uint8_t data[slots] = {};
```
<!-- end snippet -->

**Only use `load()` and `store()` with 8 bit types.**  Everything else
(`counter++`, or a `std::atomic<uint16_t>`) becomes a call to a function which has
to disable irqs.  avr-gcc doesn't provide this function.  (avr-libstdcpp has one
in `runtime/atomic.cpp`.)  Use `ATOMIC_BLOCK` from avr-libc instead, which is
shorter and easier to understand:

```C++
ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
  copy = counter;
}
```

The rest is done by the logic of the buffer: only `push()` modifies `head`,
and only `pop()` modifies `tail`.


## `[[no_unique_address]]`

Optionally the buffer stores one additional bit for every byte.  Most of the
time this isn't needed, and shouldn't cost anything.

The old code used an array with 0 elements, which is not valid C++ (gcc
allows it).  The clean solution is an empty class.  But an empty class has a
size of 1, because every object needs its own address.  Since C++20 you can
tell the compiler that you don't care about the address:

<!-- snippet: src/buffer.h cpp_no_unique_address -->
```C++
[[no_unique_address]] buffer::Markers<config.markers, slots> markers = {};
```
<!-- end snippet -->

`Markers` has a specialisation without any data.  With it `Buffer<8>` has 11
bytes:  8 bytes plus one free place, `head` and `tail`.  This is verified by a
`static_assert` in the tests.


## Other attributes

`[[...]]` is the standard syntax for what used to be `__attribute__((...))`.
Unknown attributes are ignored (with a warning).

| Attribute | Since | Meaning |
| --------- | ----- | ------- |
| `[[nodiscard]]` | C++17 | Warn if the result isn't used.  `now<uint8_t>();` alone makes no sense |
| `[[deprecated("text")]]` | C++14 | Warn if this is used, and show the text |
| `[[maybe_unused]]` | C++17 | Don't warn if an argument or variable isn't used |

The attributes of gcc are in the namespace `gnu`.  They have the same names as
before:

| Attribute | Meaning |
| --------- | ------- |
| `[[gnu::signal]]` | This is an interrupt handler (saves all registers, returns with `reti`) |
| `[[gnu::used]]` | Keep it, although nobody seems to call it |
| `[[gnu::constructor]]` | Execute before `main` |
| `[[gnu::always_inline]]` | Really inline it, even without optimization |
| `[[gnu::noinline]]` | The opposite.  Useful to look at the generated code |


## volatile

All registers are `volatile`.  C++20 has deprecated a few ways to use
such variables.  What you will most likely see is this:

```C++
uint8_t x = PORTB = 3;  // warning: using value of assignment with 'volatile'-qualified left operand is deprecated
```

It isn't clear if `PORTB` is read again.  Use two lines.  `PORTB |= 1` is fine
with avr-gcc 14.


### volatile isn't atomic

`PORTB |= 1` reads the register, changes a bit, and writes everything back.  If an irq handler
changes another bit in between, its change is lost.  The avr has the instructions `sbi` and `cbi`,
which set or clear one bit at once, and gcc uses them.  But this is an optimization, and nobody
guarantees it: with `-Og` there are three instructions.

If a single instruction is necessary the only safe way is to write it:

<!-- snippet: src/ports.h cpp_io_bit -->
```C++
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
```
<!-- end snippet -->

`"I"` means that the argument must be a constant from 0 to 63.  Because port and bit are template
arguments this is always true.  Everything longer than one instruction needs an `ATOMIC_BLOCK`
of avr-libc, or [`std::atomic`](#stdatomic).
