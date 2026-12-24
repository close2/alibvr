// Voltages for the analog comparator.  All numbers are decimal.
//   MILLIVOLT AIN0 1200         AIN1, ADC0 - ADC5: the same
//   MILLIVOLT AIN0 2000 300 0   0 mV after 300 us
#include <simavr/avr_acomp.h>

#include "simulator.h"

static avr_irq_t *input;

static void change(void *param) { avr_raise_irq(input, (uintptr_t) param); }

static int command(const char *line) {
  char name[8];
  unsigned value, us, next;
  const int count = sscanf(line, "MILLIVOLT %7s %u %u %u", name, &value, &us, &next);
  if (count < 2) return 0;
  const int number = name[3] - '0' + (name[1] == 'I' ? ACOMP_IRQ_AIN0 : ACOMP_IRQ_ADC0);
  input = avr_io_getirq(avr, AVR_IOCTL_ACOMP_GETIRQ, number);
  avr_raise_irq(input, value);
  if (count == 4) after_us(us, change, (void *) (uintptr_t) next);
  return 1;
}
DEVICE(command)
