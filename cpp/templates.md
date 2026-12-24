# Templates

[← Overview](README.md)


## Concepts

A template accepts every type.  If the type is wrong, you get an error
somewhere inside of the implementation.  With C++11 there were two ways out:

* `static_assert` inside of the function.  Good messages, but the function
  still _exists_.  Other code can't find out if it may be used.
* `std::enable_if`.  Works, but nobody can read it.

A concept is a named condition for template arguments:

<!-- snippet: src/internal/meta.h cpp_tick_concept -->
```C++
/// @brief The types which may be used for clock values.
template <typename T>
concept Tick = std::same_as<T, uint8_t> || std::same_as<T, uint16_t> ||
               std::same_as<T, uint32_t> || std::same_as<T, uint64_t>;
```
<!-- end snippet -->

It is used instead of `typename`:

```C++
template <Tick T>
T now();
```

`now<int>()` now fails where _you_ have written it, and not in line 160 of
`clock.h`.


### Asking for properties

`requires { ... }` asks: "would this code compile?".  Nothing is executed.
Every line is one condition.  If a line starts with another `requires`, it
must not only compile, but also be `true`:

<!-- snippet: src/ports.h cpp_pin_concept -->
```C++
template <typename T>
concept IsPin = requires {
  requires std::same_as<decltype(T::port), const Port>;
  requires T::bit < 8;
};
```
<!-- end snippet -->

Read: T must have a constant `port` of type `Port`, and a `bit` which is less
than 8.  All `PIN_*` types fulfill this.  You can use it for your own
functions:

<!-- snippet: doc/code/src/cpp20_examples.cpp ex_concept_use -->
```C++
template <ports::IsPin Pin>
void pulse() {
  Pin::PORT = 1;
  Pin::PORT = 0;
}
```
<!-- end snippet -->

`pulse<int>()` is an error which mentions `IsPin`.

It is also possible to ask if something can be called.  The task of an irq is a
function without arguments, or with the number of the irq:

<!-- snippet: src/irqs.h cpp_irq_task -->
```C++
template <auto F>
concept IrqTask = requires { F(); } || requires (Irq irq) { F(irq); };
```
<!-- end snippet -->


### Functions which only exist sometimes

`PIN_B1::DDR`, `PIN_B1::PORT` and `PIN_B1::PIN` are the same class with a
different template argument.  Only `DDR` should accept a `DataDirection`.

The C++11 version always had the function, which contained an error:

```C++
_Io_t_& operator=(const enum DataDirection val) {
  static_assert(io == IOReg::DDRx, "Usage of DataDirection enum for incorrect register (not DDR).");
```

Now it has a condition _behind_ the function:

```C++
const _IoBit& operator=(DataDirection value) const requires (io == IOReg::DDRx) {
```

`PIN_B1::PORT = DataDirection::Out` still doesn't compile.  The difference is
that `PORT` really has no such operator: other templates can ask for it, and
your IDE doesn't suggest it.

This works for normal member functions of a class template.  They don't
need to be templates.  `enable_if` couldn't do that.


## Fold expressions

C++11 introduced templates with any number of arguments (`typename... T`).
But there was no loop.  You had to write a recursion: one version for the last
argument, and one which handles the first argument and calls itself with the
rest.  That's how the old library executed tasks:

```C++
template <typename C>
inline static C _execTasks(C, C, _task_list::TaskList<>) {  // nothing left
  return std::numeric_limits<C>::max();
}
template <typename C, typename T, typename ...Tasks>
inline static C _execTasks(C clock, C previous, _task_list::TaskList<T, Tasks...>) {
  typedef decltype(T::run(0)) ret_t;
  C next = _exec1Task<T>(clock, previous, (ret_t*)0);       // the first task
  C other_nexts = _execTasks(clock, previous, _task_list::TaskList<Tasks...>());
  return next < other_nexts ? next : other_nexts;
}
```

Since C++17 you can put an operator between all arguments.  `...` is the place
where the arguments are repeated:

| Code | Becomes |
| ---- | ------- |
| `(f(args), ...)` | `f(a), f(b), f(c)` |
| `(args + ...)` | `a + (b + c)` |
| `(args \| ... \| 0)` | `a \| (b \| (c \| 0))` |
| `(... && args)` | `(a && b) && c` |

The parentheses belong to the syntax.

The first line is the most important one.  The comma operator executes one
after the other, so this is a "for every argument":

```C++
(_exec<irq, Slots>(), ...);  // call all irq tasks
```

### Example: or

This calculates which bits of a register are used by a list of pins.  `Bits`
are the pins, and the result for `PORTB` with `PIN_B1` and `PIN_B3` is
`0b1010`:

<!-- snippet: src/ports.h cpp_consteval_mask -->
```C++
template <Port port>
static consteval uint8_t port_mask() {
  return ((Bits::pin::port == port && Bits::pin::bit >= 0 ? _BV(Bits::pin::bit) : 0) | ... | 0);
}
```
<!-- end snippet -->

The `| 0` at the end is needed for an empty list.

### Example: stop early

`&&` and `||` stop as soon as the result is known.  This also works for a
fold.  The overflow counter consists of 7 bytes.  The second byte must only be
incremented if the first one has become 0, and so on:

<!-- snippet: src/clock.h cpp_clock_irq -->
```C++
template <unsigned... I>
inline void _increment(std::index_sequence<I...>) {
  // Increment the first byte.  Only if it becomes 0, continue with the
  // second one, and so on.
  (void) (... && (++_overflows[I] == 0));
}

inline void _overflow_irq_task() {
  _increment(std::make_index_sequence<sizeof(_overflows)>());
}
```
<!-- end snippet -->

The compiler creates `++o[0] == 0 && ++o[1] == 0 && ...`.  In 255 of 256 cases
only one byte is incremented.  (`(void)` tells the compiler that we don't care
about the result.)


## index_sequence

Fold expressions repeat something for every argument.  What if there are no
arguments, but only a number?  Create them!

`std::make_index_sequence<4>()` is an object of type
`std::index_sequence<0, 1, 2, 3>`.  The object is empty.  Its only purpose is,
that a function can get the numbers out of the _type_:

```C++
template <typename Here, unsigned... N>
inline void _exec_all(std::index_sequence<N...>) {  // N is 0, 1, 2, 3
  (_exec<_Slot<Here, N>>(), ...);
}
```

You will see this pair very often: a public function which creates the
sequence, and an internal function which uses it.

<!-- snippet: src/ports.h cpp_set_pins -->
```C++
template <IOReg io, IsPin... Pins>
  requires (sizeof...(Pins) <= 8)
inline void set_pins(uint8_t value) {
  _set_pins<io, Pins...>(value, std::make_index_sequence<sizeof...(Pins)>());
}
```
<!-- end snippet -->


## Loops with constants

Sometimes one line per argument isn't enough.  A lambda can contain as much
as you want, and is called immediately: `[&] { ... }()`.  Together with a fold
expression it is a loop whose counter is a _constant_:

<!-- snippet: src/ports.h cpp_fold_lambda -->
```C++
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
```
<!-- end snippet -->

`set_pins` has to move bits.  Bit 3 of your value might become bit 7 of the
register, which means a shift by 4.  The avr can only shift by one bit per
instruction, so all bits with the same distance should be moved together.

This loops over all distances from -7 to 7.  `mask` are the bits which must be
moved by this distance.  In most cases it is 0, and because of
[`if constexpr`](compile_time.md#if-constexpr) nothing is left.  The code is
long, but the result for `PIN_D7`, `PIN_D6`, `PIN_D5`, `PIN_D4` is:

```asm
in   r25, PORTD
andi r25, 0x0F     ; keep the other pins
swap r24           ; shift by 4
andi r24, 0xF0
or   r24, r25
out  PORTD, r24
```

The old version had 16 template arguments, and the same lines 8 times, once
for every bit.


## auto template arguments

A template argument can be a value.  But C++11 wanted to know its type first:

```C++
template <typename T, T value> struct X;  // X<void (*)(uint8_t), f>
```

Since C++17 you can write `auto`.  This is used for tasks, which might have different
arguments, and may be functions or lambdas:

```C++
template <auto F>
concept Task = ...
```

As the task is part of the type, the compiler knows which function is called.
There is no function pointer in RAM and small functions are inlined.

If you need the type use `decltype(F)`.  This is how `tasks.h` finds out
which type of clock your task wants to have.  The primary template is empty and
the specialisation "extracts" the types:

<!-- snippet: src/tasks.h cpp_task_types -->
```C++
template <typename F>
struct _TaskTypes;

template <typename T, Tick C>
  requires std::same_as<T, void> || std::same_as<T, C>
struct _TaskTypes<T (*)(C)> {
  typedef C clock_t;
  static constexpr bool returns_pause = !std::is_same_v<T, void>;
};

/// @brief Every function with one of those signatures:
/// `void f(T)` or `T f(T)` where T is `uint8_t`,... `uint64_t`.
template <auto F>
concept Task = requires { typename _TaskTypes<decltype(+F)>::clock_t; };
```
<!-- end snippet -->

`decltype(+F)` is a trick:  `+` converts functions and lambdas to a function
pointer.  Without it every lambda would have a different type.


### Function, variable or array?

The data of `modbus.h` may be `&variable`, `&array` or a function.  Specialisations find
out what it is.  The most special one which fits is used, and `requires` excludes
pointers to functions from the second:

<!-- snippet: src/modbus.h cpp_variable -->
```C++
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
```
<!-- end snippet -->


### Is there a function?

Many settings are functions, and `nullptr` means that there is none.  The obvious
test is `if constexpr (config.on_press != nullptr)`.  Surprisingly this is an error
if the function is an instance of a function template:

```
error: '(change_brightness<8> != 0)' is not a constant expression
```

On an avr address 0 exists.  At this point gcc doesn't know the address, and refuses
to promise that it isn't 0.  Comparing types is always possible.  alibvr creates one
type for the function and one for `nullptr`:

<!-- snippet: src/internal/meta.h cpp_is_set -->
```C++
template <auto f>
inline constexpr bool is_set = !std::same_as<Constant<f>, Constant<decltype(f)(nullptr)>>;
```
<!-- end snippet -->


## Structs as template arguments

The old timers had 8 template arguments:

```C++
typedef FastPwm1<ClockSelect::Clock64, OutputMode::NonInverting,
                 OutputMode::Disconnected, 1, 0, DoNothing, DoNothing, MyTask> Pwm;
```

You have to know the order, and to change the last one you must repeat all
others.

Two features of C++20 solve this.  The first one: a template argument may be an
object of a simple class.  (All members must be public, and of a type which could
be a template argument on its own.)  The second one is called _designated
initializers_: members can be set by name.  All others get their default value.

<!-- snippet: src/timers.h timer_config -->
```C++
struct Config {
  Mode mode = Mode::Normal;

  /// @brief In Hz.  Calculates the best prescale and top.
  uint32_t frequency = 0;

  ClockSelect prescale = ClockSelect::Clock64;
  /// @brief The highest value of the counter.  0 is the maximum.
  uint16_t top = 0;

  Output output_a = Output::Disconnected;
  Output output_b = Output::Disconnected;

  /// @brief Executed in the irq handler if the counter reaches the value of
  /// the unit.  In mode Ctc task_a is executed once in every period.
  Task task_a = nullptr;
  Task task_b = nullptr;
  /// @brief Executed in the irq handler if the counter overflows.
  Task task_overflow = nullptr;
};
```
<!-- end snippet -->

```C++
typedef Timer<1, {
  .mode = Mode::FastPwm,
  .task_overflow = my_task
}> Pwm;
```

The names must be in the same order as in the struct.

You may also write `Timer<1, Config{...}>`.  Officially the name can only be left out
since C++26, but gcc 14 and clang 19 accept it with `-std=c++20`.  The name is useful if
something is wrong.  With `.mdoe = Mode::FastPwm`:

```
Timer<1, {...}>        error: could not convert '{...}' ... to 'alibvr::timers::Config'
Timer<1, Config{...}>  error: 'alibvr::timers::Config' has no non-static data member named 'mdoe'
```

`Config` never exists on the avr.  Every member is a constant, which can be used in
`static_assert` and [`if constexpr`](compile_time.md#if-constexpr).  This is also
true for the function pointer: `config.task_overflow()` is a normal function
call, or is inlined.

It also makes it easy to calculate something with all settings.  This is executed by
the compiler, and returns two values:

<!-- snippet: src/timers.h cpp_prescale -->
```C++
template <uint8_t number>
consteval _PrescaleAndTop _prescale_and_top(Config config) {
  constexpr uint32_t max = std::numeric_limits<typename _Hardware<number>::value_t>::max();
  if (config.frequency == 0) {
    return {config.prescale, config.top == 0 ? max : config.top};
  }
  for (const ClockSelect prescale : _Hardware<number>::prescales) {
    if (_is_external(prescale)) continue;
    const bool up_and_down = _counts_up_and_down(config.mode);
    const uint64_t divisor =
      uint64_t(config.frequency) * static_cast<uint16_t>(prescale) * (up_and_down ? 2 : 1);
    const uint64_t ticks = (F_CPU + divisor / 2) / divisor;
    const uint64_t top = up_and_down ? ticks : ticks - 1;
    if (ticks >= 2 && top <= max) return {prescale, uint32_t(top)};
  }
  return {};
}
```
<!-- end snippet -->


### Pins as members

A pin is a type, and a struct can't have a type as member.  But a value can contain
everything we need to find the type again:

<!-- snippet: src/ports.h cpp_any_pin -->
```C++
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
```
<!-- end snippet -->

`PIN_C4()` is an object of the class `PIN_C4`.  The second constructor converts every
pin to an `AnyPin`.  It isn't `explicit`, therefore the compiler does this on its own:

```C++
typedef lcd::Lcd<{.d7 = PIN_C3(), ..., .enable = PIN_C4()}> Display;
```

Inside of `Lcd`, `PinOf<config.enable>` is the type `PIN_C4`.  Nothing of this exists on
the avr: the programs have exactly the same bytes as with pins as template arguments.


### Default values from another struct

`MyAdc::init<{.ref = Ref::ARef}>()` should only change the reference voltage.  All other
settings are those of `MyAdc`.  How can `init` know which ones you have written?  It doesn't
have to.  The default values of a member may be any constant, also a template argument:

<!-- snippet: src/adc.h cpp_overrides -->
```C++
template <Config config>
struct Overrides {
  Ref ref = config.ref;
  AnyInput input = config.input;
  Mode mode = config.mode;
  GlobalIrq global_irq = config.global_irq;
};
```
<!-- end snippet -->

`init` has the template argument `Overrides<config>`.  Every `Adc` has its own struct,
with its own default values.


## Strings as template arguments

A string literal still can't be a template argument.  But a class can, and it may
have a constructor which copies the string:

<!-- snippet: src/text.h cpp_literal -->
```C++
template <unsigned size>
struct Literal {
  char chars[size] = {};

  consteval Literal(const char (&text)[size]) {
    for (unsigned i = 0; i < size; i++) chars[i] = text[i];
  }
};

template <Literal text>
inline constexpr auto _in_flash PROGMEM = text;
```
<!-- end snippet -->

`Literal<6>` contains the characters of "Hello" (and the 0 at the end).  `size` is
found out by the compiler.  `_in_flash` is a variable with a template argument:
every text has its own.  If the same text is used twice, it is only stored once.

The last step is an operator for literals.  You can choose the suffix:

<!-- snippet: src/text.h cpp_flash_operator -->
```C++
template <alibvr::text::Literal text>
consteval alibvr::text::FlashString operator""_flash() {
  return {alibvr::text::_in_flash<text>.chars};
}
```
<!-- end snippet -->

Now `"Hello"_flash` creates the variable `_in_flash<"Hello">` in the flash, and
returns its address.  Everywhere, also in the middle of an expression.  The macro
`PSTR` of avr-libc does nearly the same, but returns a normal `const char*`:  nothing
prevents you from giving it to a function which reads from RAM.  `FlashString` is a
type on its own, therefore `print` always chooses the correct version.


## Different types in one call

C++11 already had functions with any number of arguments.  Together with a fold
expression and `auto` they become short enough to be useful:

<!-- snippet: src/uart.h cpp_print -->
```C++
static void print(auto... values) requires (!has_source) {
  (alibvr::text::print<put>(values), ...);
}
```
<!-- end snippet -->

`put` is the function which sends one character.  It is a
[template argument](#auto-template-arguments) as well, so that the same code can be
used for an lcd.


### Example: find something

Which of your registers has the address, that was sent by the modbus master?  The list of
data is a template argument.  `||` stops at the first lambda which returns `true`:

<!-- snippet: src/modbus.h cpp_find -->
```C++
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
```
<!-- end snippet -->

`f` is a lambda with a template argument.  This is the only way to call it:
`f.template operator()<Data>(index)`.


## Lambdas

Lambdas exist since C++11.  Three things have changed:

* They may be used in constants (C++17) and as template arguments (C++20).
* They are automatically `constexpr` if possible (C++17).
* Their arguments may be `auto` (C++14).

That's why a task doesn't need a name any longer:

<!-- snippet: doc/code/src/cpp20_examples.cpp ex_lambda_task -->
```C++
ALIBVR_TASK([](uint16_t) -> uint16_t {
  Led::toggle();
  return clock::ms_to_units<300>();
});
```
<!-- end snippet -->

It is exactly as big as a normal function (412 bytes flash and 11 bytes RAM for
a program with one task).  This is only possible without a capture, i.e. with
an empty `[]`.  A captured variable would have to be stored somewhere.

If the type of an argument is needed, C++20 allows template arguments in front of the
normal ones:

```C++
constexpr auto low = []<typename Pin>(Pin) {
  Pin::PORT = 0;
  Pin::DDR = DataDirection::Output;
};
low(PIN_SCL());
```

A lambda which is called immediately is also useful to create a constant with
more than one statement:

<!-- snippet: doc/code/src/cpp20_examples.cpp ex_table -->
```C++
constexpr std::array<uint8_t, 16> squares PROGMEM = [] {
  std::array<uint8_t, 16> table{};
  for (uint8_t i = 0; i < table.size(); i++) table[i] = i * i;
  return table;
}();
```
<!-- end snippet -->

The compiler executes the loop, and only the result is stored in the flash.
(See [PROGMEM](standard_library.md#constants-are-stored-in-ram) for the reason
of this keyword.)
