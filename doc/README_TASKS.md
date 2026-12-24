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

(Sleeping isn't implemented yet.)

Short tasks may also be lambdas:

```C++
+++EX_LAMBDA_TASK+++
```


## Rules

* Tasks must be registered _above_ `ALIBVR_EXEC_TASKS()`.  All others are
  silently ignored.
* Tasks must be registered in the same `.cpp` file as `ALIBVR_EXEC_TASKS()`,
  or in a header which is included by it.
* There is no limit for the number of tasks.

[How tasks and irqs are registered](cpp/registration.md) explains why.
