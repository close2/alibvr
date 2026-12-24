# Tasks

This subsystem provides functionality to periodically run tasks /
functions.

The return value of a task specifies the requested pause until the
task should be called again.

Create tasks and register them.
```C++
+++SIMPLE_TASK+++
```

Probably in your main periodically execute all tasks which are due
by calling `+++TASK_EXEC_COMMAND+++`:
```C++
for(;;) {
  +++TASK_EXEC_COMMAND+++;
}
```

As the task subsystem uses the system clock, we need to generate the
interrupt handlers after our main:
```C++
+++TASK_REGISTER_IRQS+++
```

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

```C++
+++ONE_SEC_TASK+++
```

A tasks which always returns 0 will never be ignored by ALIBVR_EXEC_TASKS and
called every time.  (Similar to void tasks.)  It will also prevent the
tasks subsystem to put the avr to sleep.

Short tasks may also be lambdas:

```C++
+++EX_LAMBDA_TASK+++
```


## Sleeping

Add `ALIBVR_SLEEP_IF_IDLE();` and `ALIBVR_EXEC_TASKS()` puts the avr to sleep
if no task is due:

```C++
+++SLEEP_EX+++
```

* Tasks which return a pause are still executed in time.
* Every irq wakes the avr, and all void tasks are executed.  Even if the irq
  occurs just before the avr goes to sleep.  Void tasks must therefore only be
  used to react to irqs.  If you want to look at a pin every few ms, write a task
  which returns a pause.
* A task which returns 0 prevents sleeping.
* The avr uses the mode _idle_: only the cpu is stopped.  All timers, the uart,
  the adc, ... continue to work.  The system clock wakes the avr at least every
  256 units (2 ms at 8 MHz).

In the simulator the cpu is running for 1.4% of the time in this example.
It costs about 190 bytes of flash and no RAM.

alibvr then uses bit 0 of the register `GPIOR0` (to remember that an irq has
occurred) and the compare unit B of `Timer0`.  Your own `ISR(...)`s also wake the
avr, but they don't set this bit:  if such an irq occurs in the few µs between the
last task and going to sleep, void tasks have to wait for the next irq (at most
256 units).


## Rules

* Tasks must be registered _above_ `ALIBVR_EXEC_TASKS()`, and in the same `.cpp`
  file or in a header which is included by it.  Otherwise linking fails with
  `undefined reference to ALIBVR_TASK_in_line_12_must_be_above_ALIBVR_EXEC_TASKS`.
* `ALIBVR_SLEEP_IF_IDLE();` must be above `ALIBVR_EXEC_TASKS()` as well.
* There is no limit for the number of tasks.

[How tasks and irqs are registered](cpp/registration.md) explains why.
