# Tasks

This subsystem provides functionality to periodically run tasks /
functions.

The return value of a task specifies the requested pause until the
task should be called again.

Create tasks and register them.
<!-- snippet: doc/code/src/task_examples.cpp simple_task -->
```C++
uint8_t toggleLed2(uint8_t) {
  Led2::toggle();
  return alibvr::clock::us_to_units<700>();
}
ALIBVR_TASK(toggleLed2);
```
<!-- end snippet -->

Probably in your main periodically execute all tasks which are due
by calling `ALIBVR_EXEC_TASKS()`:
<!-- snippet: doc/code/src/task_examples.cpp main_loop -->
```C++
for(;;) {
  ALIBVR_EXEC_TASKS();
}
```
<!-- end snippet -->

As the task subsystem uses the system clock, we need to generate the
interrupt handlers after our main:
<!-- snippet: doc/code/src/task_examples.cpp task_register_irqs -->
```C++
ALIBVR_IRQS();
```
<!-- end snippet -->

## Tasks

Every task must be a function which accepts the current time (in
units).  See [README_CLOCK](README_CLOCK.md).

The tasks subsystem differentiates between tasks which return void and
tasks which return a number (uint8_t, uint16_t, uint32_t or uint64_t).

ALIBVR_EXEC_TASKS will always call tasks (functions) which return
void.

Those void tasks should only be used for tasks which are executed after
an irq event.  (Think of those tasks as the second half of an irq
handler.)  This is important if you want the tasks subsystem to put
the avr to sleep.

If a tasks returns a number, the number is considered to be time units.
The task is then ignored by ALIBVR_EXEC_TASKS until this many time units
have passed since the last _start_ of the task.

This means if you want your task/function to execute every second
and your function is long and takes 200ms you should return
ms_to_units<1000>() and not ms_to_units<800>()!

If other tasks take too long, your task is executed as soon as possible.  (Unless they need
hours.  Tasks with `uint8_t` are the exception:  if they have to wait for more than 65536
units, which is 262 ms at 16 MHz, they might wait for one additional pause.)

The type must be big enough for the pause, otherwise the compiler warns you.  At 16 MHz an
`uint16_t` can store 262 ms, at 8 MHz 524 ms and at 1 MHz 4.2 s.

<!-- snippet: doc/code/src/task_examples.cpp one_sec_task -->
```C++
uint32_t toggleLed(uint32_t) {
  Led::toggle();
  return alibvr::clock::ms_to_units<1000>();
}
ALIBVR_TASK(toggleLed);
```
<!-- end snippet -->

A tasks which always returns 0 will never be ignored by ALIBVR_EXEC_TASKS and
called every time.  (Similar to void tasks.)  It will also prevent the
tasks subsystem to put the avr to sleep.

Short tasks may also be lambdas:

<!-- snippet: doc/code/src/cpp20_examples.cpp ex_lambda_task -->
```C++
ALIBVR_TASK([](uint16_t) -> uint16_t {
  Led::toggle();
  return clock::ms_to_units<200>();
});
```
<!-- end snippet -->


## Sleeping

Add `ALIBVR_SLEEP_IF_IDLE();` and `ALIBVR_EXEC_TASKS()` puts the avr to sleep
if no task is due:

<!-- snippet: doc/code/src/example_sleep.cpp sleep_ex -->
```C++
ALIBVR_SLEEP_IF_IDLE();

uint32_t blink(uint32_t) {
  Led::toggle();
  return alibvr::clock::ms_to_units<1000>();
}
ALIBVR_TASK(blink);

// The irq handler wakes the avr, and only remembers what has to be done.
volatile bool button_pressed = false;
ALIBVR_IRQ_TASK(INT0, [] { button_pressed = true; });

// The second half of the irq handler.  void tasks are executed after every
// irq and don't prevent sleeping.
void on_button(uint8_t) {
  if (button_pressed) {
    button_pressed = false;
    LedButton::toggle();
  }
}
ALIBVR_TASK(on_button);
```
<!-- end snippet -->

* Tasks which return a pause are still executed in time.
* Every irq wakes the avr, and all void tasks are executed.  Even if the irq
  occurs just before the avr goes to sleep.  Void tasks must therefore only be
  used to react to irqs.  If you want to look at a pin every few ms, write a task
  which returns a pause.
* A task which returns 0 prevents sleeping.
* **An [adc](README_ADC.md), which is turned on, but not converting, prevents sleeping.**
  Entering this sleep mode starts a conversion, if the adc is turned on.  Your adc task would
  get results you haven't asked for, and the avr would wake up again after every
  conversion.  Call `MyAdc::turn_off()` after your last conversion and `MyAdc::init()`
  before the next one.
* The avr uses the mode _idle_: only the cpu is stopped.  All timers, the uart,
  the adc, ... continue to work.  The system clock wakes the avr at least every
  256 units (2 ms at 8 MHz).

In the simulator the cpu is running for 1.4% of the time in this example.
It costs about 200 bytes of flash and no RAM.

alibvr then uses bit 0 of the register `GPIOR0` (to remember that an irq has
occurred) and the compare unit B of `Timer0`.  Your own `ISR(...)`s also wake the
avr, but they don't set this bit:  if such an irq occurs in the few µs between the
last task and going to sleep, void tasks have to wait for the next irq (at most
256 units).


## Rules

* Tasks must be registered _above_ `ALIBVR_EXEC_TASKS()`, and in the same `.cpp`
  file or in a header which is included by it.  Otherwise linking fails with
  `undefined reference to line 12 of main.cpp must be above ALIBVR_EXEC_TASKS()`.
* `ALIBVR_SLEEP_IF_IDLE();` must be above `ALIBVR_EXEC_TASKS()` as well.
* There is no limit for the number of tasks.

[How tasks and irqs are registered](cpp/registration.md) explains why.


## What was tested

In a simulator with 1, 8, 16 and 20 MHz:  tasks with all types, more than 20 tasks, tasks which
are delayed by other tasks, sleeping, and that no irq is missed, even if it occurs just before
the avr goes to sleep, and with the adc.  It hasn't been tested on a real avr.
