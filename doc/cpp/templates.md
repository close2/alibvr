# Templates

[← Overview](README.md)


## Concepts

A template accepts every type.  If the type is wrong, you get an error
somewhere inside of the implementation.  With C++11 there were two ways out:

* `static_assert` inside of the function.  Good messages, but the function
  still _exists_.  Other code can't find out if it may be used.
* `std::enable_if`.  Works, but nobody can read it.

A concept is a named condition for template arguments:

```C++
+++CPP_TICK_CONCEPT+++
```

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

```C++
+++CPP_PIN_CONCEPT+++
```

Read: T must have a constant `port` of type `Port`, and a `bit` which is less
than 8.  All `PIN_*` types fulfill this.  You can use it for your own
functions:

```C++
+++EX_CONCEPT_USE+++
```

`pulse<int>()` is an error which mentions `IsPin`.

It is also possible to ask if something can be called.  An adc task is
either `nullptr`, or something which can be called with a result:

```C++
+++CPP_ADC_TASK+++
```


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

```C++
+++CPP_CONSTEVAL_MASK+++
```

The `| 0` at the end is needed for an empty list.

### Example: stop early

`&&` and `||` stop as soon as the result is known.  This also works for a
fold.  The overflow counter consists of 7 bytes.  The second byte must only be
incremented if the first one has become 0, and so on:

```C++
+++CPP_CLOCK_IRQ+++
```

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

```C++
+++CPP_SET_PINS+++
```


## Loops with constants

Sometimes one line per argument isn't enough.  A lambda can contain as much
as you want, and is called immediately: `[&] { ... }()`.  Together with a fold
expression it is a loop whose counter is a _constant_:

```C++
+++CPP_FOLD_LAMBDA+++
```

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

Since C++17 you can write `auto`.  This is used for the task of the `Adc`,
which might be `nullptr`, a function or a lambda:

```C++
template <Ref DefaultRef             = Ref::AVcc,
          typename DefaultInput      = Input::Unset,
          Mode DefaultMode           = Mode::SingleConversion,
          auto Task                  = nullptr,
          GlobalIrq DefaultGlobalIrq = GlobalIrq::Auto>
  requires AdcTask<Task>
class Adc {
```

As the task is part of the type, the compiler knows which function is called.
There is no function pointer in RAM and small functions are inlined.

If you need the type use `decltype(Task)`.  This is how `tasks.h` finds out
which type of clock your task wants to have.  The primary template is empty and
the specialisation "extracts" the types:

```C++
+++CPP_TASK_TYPES+++
```

`decltype(+F)` is a trick:  `+` converts functions and lambdas to a function
pointer.  Without it every lambda would have a different type.


### Function, variable or array?

The data of `modbus.h` may be `&variable`, `&array` or a function.  Specialisations find
out what it is.  The most special one which fits is used, and `requires` excludes
pointers to functions from the second:

```C++
+++CPP_VARIABLE+++
```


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

```C++
+++CPP_IS_SET+++
```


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

```C++
+++TIMER_CONFIG+++
```

```C++
typedef Timer<1, Config{
  .mode = Mode::FastPwm,
  .task_overflow = my_task
}> Pwm;
```

The names must be in the same order as in the struct.

`Config` never exists on the avr.  Every member is a constant, which can be used in
`static_assert` and [`if constexpr`](compile_time.md#if-constexpr).  This is also
true for the function pointer: `config.task_overflow()` is a normal function
call, or is inlined.

It also makes it easy to calculate something with all settings.  This is executed by
the compiler, and returns two values:

```C++
+++CPP_PRESCALE+++
```


## Strings as template arguments

A string literal still can't be a template argument.  But a class can, and it may
have a constructor which copies the string:

```C++
+++CPP_LITERAL+++
```

`Literal<6>` contains the characters of "Hello" (and the 0 at the end).  `size` is
found out by the compiler.  `_in_flash` is a variable with a template argument:
every text has its own.  If the same text is used twice, it is only stored once.

The last step is an operator for literals.  You can choose the suffix:

```C++
+++CPP_FLASH_OPERATOR+++
```

Now `"Hello"_flash` creates the variable `_in_flash<"Hello">` in the flash, and
returns its address.  Everywhere, also in the middle of an expression.  The macro
`PSTR` of avr-libc does nearly the same, but returns a normal `const char*`:  nothing
prevents you from giving it to a function which reads from RAM.  `FlashString` is a
type on its own, therefore `print` always chooses the correct version.


## Different types in one call

C++11 already had functions with any number of arguments.  Together with a fold
expression and `auto` they become short enough to be useful:

```C++
+++CPP_PRINT+++
```

`put` is the function which sends one character.  It is a
[template argument](#auto-template-arguments) as well, so that the same code can be
used for an lcd.


### Example: find something

Which of your registers has the address, that was sent by the modbus master?  The list of
data is a template argument.  `||` stops at the first lambda which returns `true`:

```C++
+++CPP_FIND+++
```

`f` is a lambda with a template argument.  This is the only way to call it:
`f.template operator()<Data>(index)`.


## Lambdas

Lambdas exist since C++11.  Three things have changed:

* They may be used in constants (C++17) and as template arguments (C++20).
* They are automatically `constexpr` if possible (C++17).
* Their arguments may be `auto` (C++14).

That's why a task doesn't need a name any longer:

```C++
+++EX_LAMBDA_TASK+++
```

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

```C++
+++EX_TABLE+++
```

The compiler executes the loop, and only the result is stored in the flash.
(See [PROGMEM](standard_library.md#constants-are-stored-in-ram) for the reason
of this keyword.)
