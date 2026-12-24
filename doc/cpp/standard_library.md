# The standard library on an avr

[← Overview](README.md)

avr-gcc supports C++20, but comes without the C++ standard library: there is no
`<concepts>`, `<array>` or `<algorithm>`.

alibvr uses [avr-libstdcpp](https://github.com/modm-io/avr-libstdcpp), which
provides the original headers of gcc, adapted for avr-libc.  It is a git
submodule:

```sh
git submodule update --init
avr-gcc -std=c++20 -fno-exceptions -fno-rtti \
  -I alibvr/src -I alibvr/third_party/avr-libstdcpp/include ...
```

If you forget it you will get an `#error` with this explanation.


## What alibvr uses

| Header | Used for |
| ------ | -------- |
| `<concepts>`, `<type_traits>` | [`std::same_as`](templates.md#concepts), `std::is_same_v` |
| `<utility>` | [`std::index_sequence`](templates.md#index_sequence) |
| `<limits>` | `std::numeric_limits<T>::max()` |
| `<numeric>` | [`std::gcd`](compile_time.md#constexpr) |
| `<bit>` | [`std::bit_cast`](types.md#stdbit_cast), [`std::endian`](types.md#stdendian) |
| `<atomic>` | [`std::atomic<uint8_t>`](types.md#stdatomic) |
| `<optional>` | [`std::optional<uint8_t>`](#stdoptional) |
| `<span>`, `<array>` | [`std::span<const uint8_t>`](#stdspan) |

Nothing of this creates any code on its own.  The examples have exactly the same
size with those headers as with handwritten replacements.


## What you can use in your programs

Not everything in the standard library is made for 2 kB of RAM.  A good rule is:

* Used by the compiler, or a small function: use it.
* Needs `new`: don't.

This is the size of complete programs which do nearly nothing else.
(avr-gcc 14.2 `-Os`, an empty `main` needs 138 bytes):

| Program | Flash | RAM |
| ------- | ----: | --: |
| `b < 7 ? b : 7` | 144 | 0 |
| `std::min` | 144 | 0 |
| `uint8_t a[8]` | 186 | 8 |
| `std::array<uint8_t, 8>` | 186 | 8 |
| function returning `bool` and a reference | 174 | 0 |
| function returning `std::optional<uint8_t>` | 154 | 0 |
| function pointer | 174 | 2 |
| `std::function<void()>` | 402 | 8 |
| `std::vector<uint8_t>` with 8 elements | 1010 | 36 + heap |
| `std::map<uint8_t, uint8_t>` with 8 elements | 2250 | 10 + heap |

### std::optional

Is the best way to say "there might be no result":

```C++
+++EX_OPTIONAL+++
```

```C++
+++EX_OPTIONAL_USE+++
```

You can't forget to check if there is a value by accident, as you could with a
magic number like 0xFF.  And it is even smaller than a `bool` and a reference,
because both bytes are returned in registers.

`Uart::read()` uses it, and this internal function which reads a byte from
the hardware:

```C++
+++CPP_OPTIONAL_UART+++
```

`return c;` creates an optional with a value, `return {};` an empty one.

### std::span

In C a function which sends some bytes has two arguments: a pointer and a size.
Every caller has to make sure that they belong together.

A `std::span<uint8_t>` (C++20) is a pointer and a size.  It is created
automatically from arrays, and knows how big they are:

```C++
+++SPI_BYTES+++
```

* `std::span<const uint8_t>` if the function only reads, `std::span<uint8_t>` if
  it writes into the array.
* `for (uint8_t& c : span)`, `span[i]` and `span.size()` work as expected.
  Indices are not checked.
* `{pointer, size}` creates one by hand.
* A span doesn't own the bytes.  Like a pointer it must not be used after the array
  is gone.

It is passed in registers, and exactly as big as two arguments.

### std::chrono

Durations with different units, which are converted by the compiler.  This is a
type for the units of the system clock at 8 MHz:

```C++
+++EX_CHRONO+++
```

It's free for constants.  alibvr doesn't use it, because tasks would have
to return such types instead of simple numbers.


## Traps

### Registers are volatile

Many functions of the standard library accept references.  A register can't be
converted to a (non `volatile`) reference:

```C++
std::min(PINB, uint8_t(100));  // error: no matching function
```

Read the register first:

```C++
+++EX_VOLATILE+++
```

### Constants are stored in RAM

This has nothing to do with the standard library, but it's easy to forget: on
the ATmega328 every constant array is copied to RAM when the program starts,
even if it is `constexpr`.  (Unless the compiler doesn't need the array any
longer, because all indices are constants.)

Tables must be marked with `PROGMEM`, and read with `pgm_read_byte`:

```C++
+++EX_TABLE+++
```

### Undefined references

Most of avr-libstdcpp consists of header files, but not everything.  If you see
an `undefined reference to std::__throw_...` add the files in
`third_party/avr-libstdcpp/src` to your program.  `new` and `delete` are
in `third_party/avr-libstdcpp/runtime`.

Before you do that: do you really need this class?

### What doesn't work

`<iostream>`, `<format>`, `<thread>`, `<mutex>` and exceptions.  See the
[list of avr-libstdcpp](https://github.com/modm-io/avr-libstdcpp/blob/master/docs/limitations.md).
