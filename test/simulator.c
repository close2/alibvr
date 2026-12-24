// Runs a program in simavr and prints everything it sends.
//   simulator <file.elf> <f_cpu>
// If the program prints a line "SEND abc", "abc" is sent back to its uart.
// (The program simavr has no input.)  Stops after 60 simulated seconds.
//
// Differences between simavr 1.6 and a real chip, which are important for tests:
// - Every write to TIFRn clears all flags of the timer, not only those with a 1.
// - A stopped timer always reads 0.
// - UDRE0 stays 0 after the transmitter has been turned off and on again.
// - Entering sleep doesn't start an adc conversion (noise reduction).
// - There are no frame and parity errors.
#include <simavr/avr_uart.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static avr_irq_t *input;
static char line[256];
static unsigned length;

static void on_output(struct avr_irq_t *irq, uint32_t value, void *param) {
  (void) irq, (void) param;
  putchar(value);
  if (value != '\n') {
    if (length < sizeof(line) - 1) line[length++] = value;
    return;
  }
  line[length] = 0;
  length = 0;
  if (strncmp(line, "SEND ", 5) == 0) {
    for (const char *c = line + 5; *c; c++) avr_raise_irq(input, *c);
  }
}

// The default implementation waits in real time.
static void dont_sleep(avr_t *avr, avr_cycle_count_t cycles) { (void) avr, (void) cycles; }

int main(int argc, char **argv) {
  if (argc != 3) return 2;
  static elf_firmware_t firmware;
  if (elf_read_firmware(argv[1], &firmware)) return 2;
  avr_t *avr = avr_make_mcu_by_name("atmega328p");
  if (!avr) return 2;
  avr_init(avr);
  avr_load_firmware(avr, &firmware);
  avr->frequency = atol(argv[2]);
  avr->sleep = dont_sleep;

  uint32_t flags = 0;  // disable the output of simavr
  avr_ioctl(avr, AVR_IOCTL_UART_SET_FLAGS('0'), &flags);
  input = avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_INPUT);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_OUTPUT), on_output, NULL);

  int state = cpu_Running;
  while (state != cpu_Done && state != cpu_Crashed && avr->cycle < 60ULL * avr->frequency) {
    state = avr_run(avr);
  }
  return state == cpu_Done ? 0 : 1;
}
