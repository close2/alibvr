# Experimental

Nothing in this directory is ready to be used.  Those headers were written for
the C++11 version of alibvr and have not been converted yet.  None of the
drivers compiles, except for `modbus.h`.

| Files | State |
| ----- | ----- |
| `modbus.h` | Compiles.  Protocol logic fixed and tested (`test/sim/modbus.cpp`).  Data and connection still need the old lists. |
| `serial_modbus.h` | Connects `modbus.h` with a uart.  Needs `uart.h`. |
| `uart.h`, `uart2.h`, `transmission.h` | Two different attempts.  `buffer.h` can already be used for them. |
| `pulse_uart.h` | Needs `transmission.h` and the new irq and task registration. |
| `timer0.h`, `timer1.h`, `timer2.h` | PWM and timers.  Note that `Timer0` is used by `clock.h`. |
| `servo.h` | Needs `internal/timer.h`. |
| `buttons.h` | Needs the new irq registration (`ALIBVR_IRQ_TASK(PCINT0, ...)`). |
| `spi.h`, `spi2.h` | Two different attempts. |
| `twi.h` | A copy of `spi.h`, which has only partially been changed to TWI. |
| `lcd.h` | Uses `set_8_bits` with registers, which has been replaced by `set_pins` and `set_bits`. |
| `mini_task_a.h`, `mini_task_b.h` | Experiments. |
| `limits.h`, `type_traits.h` | Replaced by the headers of avr-libstdcpp.  Can be removed as soon as nothing uses them. |

## Converting a driver

1. Replace `#include REGISTER_*` with `ALIBVR_IRQ_TASK` or a macro similar to
   `ALIBVR_ADC` (see the end of `src/adc.h`).
2. Put it into `namespace alibvr::...` and use `alibvr::ports`,
   `alibvr::clock`,...
3. Write a test in `test/sim`.
4. Move it to `src`.  `test/run_tests.py` then verifies that the header can be
   included on its own.
