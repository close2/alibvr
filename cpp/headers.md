# Header only libraries

[← Overview](README.md)

alibvr consists of header files only.  This allows the compiler to
inline everything, but has one problem: if two `.cpp` files include the same
header, everything in it exists twice.

The _one definition rule_ says that this is an error for functions and
variables.  The linker complains about a "multiple definition".  With C++11
there was a solution for functions (`inline`) and one for templates (they may
be defined more than once).  There was none for variables.


## inline variables

This was the old way to create a variable in a header:

```C++
static _Clock Clock;
```

`static` means that every `.cpp` file has its _own_ variable.  It compiles, but
a program with two files had two clocks.  The other way was a static member of
a template, because templates are allowed to exist more than once:

```C++
template <enum Port p, int8_t b> typename Pin<p, b>::_DDR  Pin<p, b>::DDR;
template <enum Port p, int8_t b> typename Pin<p, b>::_PORT Pin<p, b>::PORT;
template <enum Port p, int8_t b> typename Pin<p, b>::_PIN  Pin<p, b>::PIN;
```

Since C++17 variables may be `inline`.  Similar to functions this doesn't
mean that something is inlined, but: "there may be more than one definition,
they are all the same, use one of them".

<!-- snippet: src/clock.h cpp_inline_variable -->
```C++
inline constinit uint8_t _overflows[7] = {};
```
<!-- end snippet -->

Those are the possible combinations:

| Declaration in a header | Number of variables | May be modified |
| ----------------------- | ------------------- | --------------- |
| `static int x` | one per `.cpp` file | yes |
| `inline int x` | one | yes |
| `inline constinit int x = 1` | one, initialized without code | yes |
| `inline constexpr int x = 1` | one, or none if only the value is needed | no |


### Inside of classes

`static constexpr` members are automatically `inline` since C++17.  The
infamous second line outside of the class isn't necessary any longer:

```C++
struct A { static constexpr uint8_t bit = 1; };
constexpr uint8_t A::bit;  // C++11: undefined reference to A::bit, if you forget it
```

Other static members need the keyword.  This is the complete memory management
of `Static_Buffer`:

<!-- snippet: src/buffer.h cpp_constinit -->
```C++
static inline constinit Buffer<buffer_size, UseMarkers, OverwriteIfFull> buffer;
```
<!-- end snippet -->


## Nested namespaces

Since C++17 it is possible to write `namespace alibvr::clock {` instead of two
nested namespaces.

This is only a shorter syntax, but it was the reason to solve another problem.
The old library had the global namespaces `clock`, `ports`, `tasks`,... and
macros to rename them, because short names easily clash with something else.
In fact one of them always did:  `<time.h>` of avr-libc declares a function
`clock()`.  It was not possible to include both `clock.h` and `<time.h>`.  (Or
`<chrono>`, which includes it.)

Now everything is in `alibvr`, and the macros are gone:

```C++
using namespace alibvr;         // clock::ms_to_units, ports::DataDirection
using namespace alibvr::clock;  // ms_to_units
```

Both work together with `<time.h>`:  in front of `::` the compiler only looks for
namespaces and types, and ignores the function `clock()`.

The `PIN_*` names are still global, similar to `PORTB` in avr-libc.


## Something different in every file

Sometimes you want the opposite of `inline`.  Tasks are numbered, and every
`.cpp` file starts with number 0.  If the numbers were the only difference,
then `_Slot<0>` would exist twice, with a different content.  The
compiler never sees both files at the same time.  The linker would simply
use one of them, and the other task would never be executed.  There is no
error message for this mistake!

An anonymous namespace creates names which are only valid in one `.cpp` file:

<!-- snippet: src/internal/meta.h cpp_here -->
```C++
namespace alibvr::internal {
  namespace {
    /// @brief A different type in every .cpp file.
    ///
    /// Tasks and irq tasks are numbered with `__COUNTER__`, which starts
    /// at 0 in every .cpp file.  Adding this type to the number makes
    /// sure, that number 0 of a.cpp isn't mixed up with number 0 of b.cpp.
    struct here;
  }
}
```
<!-- end snippet -->

`_Slot<here, 0>` is therefore a different type in every file.

`struct here;` is never defined.  It isn't necessary, as it is only used as a
name.

This was already possible with C++98.  It is mentioned here, because usually
it is a mistake to use an anonymous namespace in a header.
