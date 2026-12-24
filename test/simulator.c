// Runs a program in simavr and prints everything it sends.
//   simulator <file.elf> <f_cpu> [<script>]
// Stops after 60 simulated seconds.
//
// With a script (test/examples/*.txt) the program isn't a test, but one of the examples.
// Every line of the script contains the time in ms and a command, which is then executed.
//
// The program controls the simulator by printing one of those lines (all numbers
// are hexadecimal, unless noted otherwise):
//   SEND abc           sends "abc" to the uart
//   SENDX 3A 0D        the same with bytes
//   SENDX 01 = 02 03   additionally the next bytes sent by the uart must be 02 03
//   PIN D2 0           changes an input
//   WIRE B1 D3         connects an output with an input
//   KEY C1 D7          closes a switch between a row (C1) and an input with pull up
//   KEY OFF            opens it again
//   HIGH B1 1500       the last pulse on B1 must have been 1500 us long (decimal)
//   PERIOD B1 20000    the time between the last two pulses (decimal)
//   SPI 01 02 = FF 03  sends bytes to the spi slave, and compares the replies
//   LCD 0 Hello        the first line of the display must start with Hello
//   TWI STUCK 1        a device holds SCL low, until TWI STUCK 0
//   VOLTAGE 0 1100     PIN_ADC0 has 1100 mV (decimal)
//   LEVEL B1 1         B1 must be high
//   CHANGES B1 3 5     the level of B1 must have changed 3 - 5 times since the last
//                      CHANGES (decimal)
//   EEPROM 0 = 01 02   compares the internal eeprom
//   UART text          (only in a script)  the program must have printed this text since
//                      the last UART
//   UART_NOT text      it must never have printed this text
// Results are printed as "ok   ..." or "FAIL ...".  A line which starts with an unknown
// command is an error.
//
// Connected devices:
//   spi: replies with the previous byte + 1
//   twi: an eeprom (24C02, 256 bytes) with the address 50
//   lcd: HD44780, D7-D4: C3-C0, enable: C4, register select: C5
// More devices are in test/devices.  See simulator.h
//
// Differences between simavr 1.6 and a real chip, which are important for tests:
// - Every write to TIFRn clears all flags of the timer, not only those with a 1.
// - A stopped timer always reads 0.
// - UDRE0 stays 0 after the transmitter has been turned off and on again.
// - sbi and cbi of a PINx register toggle all pins which are high.
// - There are no frame and parity errors.
// - External irqs which have started with a low level never stop, even if the
//   condition is changed.
// - An input with a pull up is reset to 1 if anything is written to its port.
// - Spi always needs 100 us per byte, and twi 9 us.
// - Twi as slave is incomplete.
// - Clearing the display doesn't move the cursor.
// - A pin which is disconnected from pwm keeps its last level, instead of returning to PORT.
// - The noise canceler of the input capture doesn't exist.
// - sbrc, sbrs and cpse in front of `adiw r24, 12` - 15 also skip the next instruction.
// Repaired in this file:
// - Entering sleep starts an adc conversion (idle and noise reduction).
// - Twi with polling instead of irqs.
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <simavr/avr_adc.h>
#include <simavr/avr_eeprom.h>
#include <simavr/avr_ioport.h>
#include <simavr/avr_spi.h>
#include <simavr/avr_twi.h>
#include <simavr/avr_uart.h>
#include <simavr/parts/hd44780.h>
#include <simavr/parts/i2c_eeprom.h>
#include <simavr/sim_avr.h>
#include <simavr/sim_elf.h>

#include "simulator.h"

avr_t *avr;
static char line[1024];  // the current command
static char text[1024];  // the current line of the program, printed when it is complete
static unsigned length;

// Is also called while the program prints something.
void report(int ok, const char *format, ...) {
  va_list args;
  va_start(args, format);
  printf(ok ? "ok   " : "FAIL ");
  vprintf(format, args);
  printf("  (%s)\n", line);
  va_end(args);
}

unsigned parse_bytes(const char *text, uint8_t *bytes, unsigned max) {
  unsigned count = 0;
  int used;
  unsigned value;
  while (count < max && sscanf(text, " %x%n", &value, &used) == 1) {
    bytes[count++] = value;
    text += used;
  }
  return count;
}

// ---------------------------------------------------------------- devices
static int (*commands[16])(const char *);
static unsigned command_count;

void add_command(int (*f)(const char *)) { commands[command_count++] = f; }

double micros(void) { return avr->cycle * 1e6 / avr->frequency; }

typedef struct {
  void (*f)(void *);
  void *param;
} call_t;

static avr_cycle_count_t on_timer(avr_t *a, avr_cycle_count_t when, void *param) {
  (void) a, (void) when;
  const call_t call = *(call_t *) param;
  free(param);
  call.f(call.param);
  return 0;
}

void after_us(double us, void (*f)(void *), void *param) {
  // simavr identifies timers with the function and the parameter.
  call_t *call = malloc(sizeof(call_t));
  *call = (call_t) {f, param};
  avr_cycle_timer_register(avr, us * avr->frequency / 1e6 + 0.5, on_timer, call);
}

// ---------------------------------------------------------------- pins
typedef struct {
  int value;
  avr_cycle_count_t rise, previous_rise, high;
  unsigned changes;
} pin_t;
static pin_t pins[3][8];

avr_irq_t *pin_irq(const char *name) {
  return avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(name[0]), name[1] - '0');
}

static void on_pin(struct avr_irq_t *irq, uint32_t value, void *param) {
  (void) irq;
  pin_t *pin = param;
  value = value & 1;
  if ((int) value == pin->value) return;
  pin->value = value;
  pin->changes++;
  if (value) {
    pin->previous_rise = pin->rise;
    pin->rise = avr->cycle;
  } else {
    pin->high = avr->cycle - pin->rise;
  }
}

// A switch between a pin, which is either low or an input, and an input.
static char key_row[4], key_column[4];

static void on_direction(struct avr_irq_t *irq, uint32_t direction, void *param) {
  (void) irq, (void) param;
  if (key_row[0]) avr_raise_irq(pin_irq(key_column), !(direction >> (key_row[1] - '0') & 1));
}

void set_pin(const char *name, int value) { avr_raise_irq(pin_irq(name), value); }

typedef struct {
  void (*f)(int, void *);
  void *param;
  int value;
} listener_t;

static void on_listened_pin(struct avr_irq_t *irq, uint32_t value, void *param) {
  (void) irq;
  listener_t *listener = param;
  if ((int) (value & 1) == listener->value) return;
  listener->value = value & 1;
  listener->f(listener->value, listener->param);
}

void on_pin_change(const char *name, void (*f)(int, void *), void *param) {
  listener_t *listener = malloc(sizeof(listener_t));
  *listener = (listener_t) {f, param, pin_irq(name)->value & 1};
  avr_irq_register_notify(pin_irq(name), on_listened_pin, listener);
}

struct open_drain_t {
  char pin[4];
  void (*f)(int, void *);
  void *param;
  int allow_high, avr_is_low, device_is_low;
};

// The registers of port B start at 0x23: PINB, DDRB, PORTB, PINC,...
static avr_io_addr_t pin_register(const char *pin) { return 0x23 + 3 * (pin[0] - 'B'); }

static void update_open_drain(open_drain_t *line) {
  set_pin(line->pin, !line->avr_is_low && !line->device_is_low);
}

// Runs after the function of simavr, which has already set the pin.
static void after_port(avr_t *a, avr_io_addr_t address, uint8_t value, void *param) {
  (void) address, (void) value;
  open_drain_t *line = param;
  const uint8_t mask = 1 << (line->pin[1] - '0');
  const int is_output = a->data[pin_register(line->pin) + 1] & mask;
  const int is_high = a->data[pin_register(line->pin) + 2] & mask;
  if (is_output && is_high && !line->allow_high) report(0, "%s is actively high", line->pin);
  const int is_low = is_output && !is_high;
  const int has_changed = is_low != line->avr_is_low;
  line->avr_is_low = is_low;
  update_open_drain(line);
  if (has_changed) line->f(is_low, line->param);
}

open_drain_t *open_drain(const char *pin, void (*f)(int, void *), void *param, int allow_high) {
  open_drain_t *line = calloc(1, sizeof(open_drain_t));
  strcpy(line->pin, pin);
  line->f = f;
  line->param = param;
  line->allow_high = allow_high;
  avr_register_io_write(avr, pin_register(pin) + 1, after_port, line);
  avr_register_io_write(avr, pin_register(pin) + 2, after_port, line);
  update_open_drain(line);
  return line;
}

void pull_down(open_drain_t *line, int is_low) {
  line->device_is_low = is_low;
  update_open_drain(line);
}

static void check_time(const char *name, avr_cycle_count_t cycles, long expected) {
  const double us = cycles * 1e6 / avr->frequency;
  const double tolerance = 10 + 80e6 / avr->frequency;  // One unit of the clock, and a few instructions
  report(us > expected - tolerance && us < expected + tolerance, "%s: %.1f us", name, us);
}

// ---------------------------------------------------------------- spi
static avr_irq_t *spi_input;
static uint8_t spi_previous = 0xFF;
static uint8_t spi_send[32], spi_expect[32];
static unsigned spi_count, spi_expected_count, spi_position, spi_errors;

typedef struct {
  int is_selected;
  void (*on_select)(int, void *);
  int (*on_byte)(uint8_t, void *);
  void *param;
} spi_device_t;
static spi_device_t spi_devices[8];
static unsigned spi_device_count;

static void on_spi_select(int value, void *param) {
  spi_device_t *device = param;
  device->is_selected = !value;
  if (device->on_select) device->on_select(!value, device->param);
}

void spi_device(const char *select, void (*on_select)(int, void *), int (*on_byte)(uint8_t, void *),
                void *param) {
  spi_device_t *device = &spi_devices[spi_device_count++];
  *device = (spi_device_t) {select == NULL, on_select, on_byte, param};
  if (select) {
    set_pin(select, 1);  // pull up
    on_pin_change(select, on_spi_select, device);
  }
}

static void on_spi(struct avr_irq_t *irq, uint32_t value, void *param) {
  (void) irq, (void) param;
  if (spi_device_count) {
    int reply = -1;
    for (unsigned i = 0; i < spi_device_count; i++) {
      spi_device_t *device = &spi_devices[i];
      if (!device->is_selected) continue;
      const int r = device->on_byte(value, device->param);
      if (r < 0) continue;
      if (reply >= 0) report(0, "two spi devices are selected");
      reply = r;
    }
    avr_raise_irq(spi_input, reply < 0 ? 0xFF : reply);
    return;
  }
  if (spi_count) {  // the avr is the slave
    if (spi_position < spi_expected_count && spi_expect[spi_position] != value) {
      printf("spi: byte %u is %02X\n", spi_position, (unsigned) value);
      spi_errors++;
    }
    return;
  }
  avr_raise_irq(spi_input, (uint8_t) (spi_previous + 1));
  spi_previous = value;
}

static avr_cycle_count_t spi_next(avr_t *a, avr_cycle_count_t when, void *param) {
  (void) a, (void) param;
  if (spi_position == spi_count) {
    report(spi_errors == 0, "spi slave");
    spi_count = 0;
    return 0;
  }
  avr_raise_irq(spi_input, spi_send[spi_position]);
  spi_position++;
  return when + avr->frequency / 1000;
}

// ---------------------------------------------------------------- twi
// simavr 1.6 was only made for irq handlers, and returns the status of a data
// byte for the address.  Those functions run after the ones of simavr.
static void after_twcr(avr_t *a, avr_io_addr_t address, uint8_t value, void *param) {
  (void) param;
  if (value & 0x80) a->data[address] &= 0x7F;  // Writing 1 clears TWINT.
}

static void after_twdr(avr_t *a, avr_io_addr_t address, uint8_t value, void *param) {
  (void) a, (void) address, (void) value;
  avr_twi_t *twi = param;
  if (!(twi->state & TWI_COND_ADDR)) twi->state &= ~TWI_COND_WRITE;
}

// A device holds the clock line low: nothing ever finishes.
static int twi_is_stuck;
static uint8_t read_twcr(avr_t *a, avr_io_addr_t address, void *param) {
  (void) param;
  return twi_is_stuck ? a->data[address] & 0x7F : a->data[address];
}

static void repair_twi(void) {
  for (int i = 0; i < avr->interrupts.vector_count; i++) {
    avr_int_vector_t *vector = avr->interrupts.vector[i];
    if (vector->vector != 24) continue;
    avr_twi_t *twi = (avr_twi_t *) ((char *) vector - offsetof(avr_twi_t, twi));
    avr_register_io_write(avr, twi->r_twcr, after_twcr, NULL);
    avr_register_io_read(avr, twi->r_twcr, read_twcr, NULL);
    avr_register_io_write(avr, twi->r_twdr, after_twdr, twi);
  }
}

typedef struct {
  uint8_t address;
  int is_selected;
  const twi_functions_t *functions;
  void *param;
} twi_device_t;

static void on_twi(struct avr_irq_t *irq, uint32_t value, void *param) {
  (void) irq;
  twi_device_t *device = param;
  const avr_twi_msg_irq_t message = {.u.v = value};
  const uint8_t type = message.u.twi.msg, address = message.u.twi.addr;
  avr_irq_t *input = avr_io_getirq(avr, AVR_IOCTL_TWI_GETIRQ(0), TWI_IRQ_INPUT);
  if (type & TWI_COND_STOP) {
    if (device->is_selected && device->functions->stop) device->functions->stop(device->param);
    device->is_selected = 0;
  }
  if (type & TWI_COND_START) {
    device->is_selected = address >> 1 == device->address;
    if (device->is_selected) {
      if (device->functions->start) device->functions->start(address & 1, device->param);
      avr_raise_irq(input, avr_twi_irq_msg(TWI_COND_ACK, address, 1));
    }
  }
  if (!device->is_selected) return;
  if (type & TWI_COND_WRITE) {
    const int ack = device->functions->write(message.u.twi.data, device->param);
    if (ack) avr_raise_irq(input, avr_twi_irq_msg(TWI_COND_ACK, address, 1));
  }
  if (type & TWI_COND_READ) {
    const uint8_t c = device->functions->read(device->param);
    avr_raise_irq(input, avr_twi_irq_msg(TWI_COND_READ, address, c));
  }
}

void twi_device(uint8_t address, const twi_functions_t *functions, void *param) {
  twi_device_t *device = malloc(sizeof(twi_device_t));
  *device = (twi_device_t) {address, 0, functions, param};
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_TWI_GETIRQ(0), TWI_IRQ_OUTPUT), on_twi, device);
}

// ---------------------------------------------------------------- uart
static avr_irq_t *uart_input;
static uint8_t expect[256];
static unsigned expect_count, expect_position, expect_errors;
static hd44780_t lcd;

// Everything an example has printed
static char output[1 << 16];
static unsigned output_length, output_position;

static int is_capital(char c) { return (c >= 'A' && c <= 'Z') || c == '_'; }

static void command(void) {
  char a[4], b[4];
  unsigned number, max;
  long us;
  uint8_t bytes[128];
  for (unsigned i = 0; i < command_count; i++) {
    if (commands[i](line)) return;
  }
  if (strncmp(line, "SEND ", 5) == 0) {
    for (const char *c = line + 5; *c; c++) avr_raise_irq(uart_input, *c);
  } else if (strncmp(line, "SENDX ", 6) == 0) {
    const unsigned count = parse_bytes(line + 6, bytes, sizeof(bytes));
    for (unsigned i = 0; i < count; i++) avr_raise_irq(uart_input, bytes[i]);
    const char *expected = strchr(line, '=');
    if (expected) {
      expect_count = parse_bytes(expected + 1, expect, sizeof(expect));
      expect_position = expect_errors = 0;
    }
  } else if (sscanf(line, "PIN %2s %u", a, &number) == 2) {
    avr_raise_irq(pin_irq(a), number);
  } else if (sscanf(line, "WIRE %2s %2s", a, b) == 2) {
    avr_connect_irq(pin_irq(a), pin_irq(b));
  } else if (strcmp(line, "KEY OFF") == 0) {
    key_row[0] = 0;
    avr_raise_irq(pin_irq(key_column), 1);
  } else if (sscanf(line, "KEY %2s %2s", key_row, key_column) == 2) {
    avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(key_row[0]), IOPORT_IRQ_DIRECTION_ALL),
                            on_direction, NULL);
  } else if (sscanf(line, "HIGH %2s %ld", a, &us) == 2) {
    check_time(a, pins[a[0] - 'B'][a[1] - '0'].high, us);
  } else if (sscanf(line, "PERIOD %2s %ld", a, &us) == 2) {
    const pin_t *pin = &pins[a[0] - 'B'][a[1] - '0'];
    check_time(a, pin->rise - pin->previous_rise, us);
  } else if (strncmp(line, "SPI ", 4) == 0) {
    const char *expected = strchr(line, '=');
    spi_count = parse_bytes(line + 4, spi_send, sizeof(spi_send));
    spi_expected_count = expected ? parse_bytes(expected + 1, spi_expect, sizeof(spi_expect)) : 0;
    spi_position = spi_errors = 0;
    avr_cycle_timer_register(avr, avr->frequency / 1000, spi_next, NULL);
  } else if (sscanf(line, "VOLTAGE %u %u", &number, &max) == 2) {
    avr_raise_irq(avr_io_getirq(avr, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_ADC0 + number), max);
  } else if (sscanf(line, "TWI STUCK %u", &number) == 1) {
    twi_is_stuck = number;
  } else if (sscanf(line, "LEVEL %2s %u", a, &number) == 2) {
    const unsigned level = pin_irq(a)->value & 1;
    report(level == number, "%s is %u", a, level);
  } else if (sscanf(line, "CHANGES %2s %u %u", a, &number, &max) == 3) {
    pin_t *pin = &pins[a[0] - 'B'][a[1] - '0'];
    report(pin->changes >= number && pin->changes <= max, "%s: %u changes", a, pin->changes);
    pin->changes = 0;
  } else if (sscanf(line, "EEPROM %x =", &number) == 1) {
    const unsigned count = parse_bytes(strchr(line, '=') + 1, bytes, sizeof(bytes));
    avr_eeprom_desc_t memory = {.ee = NULL};
    avr_ioctl(avr, AVR_IOCTL_EEPROM_GET, &memory);
    report(count && memory.ee && memcmp(memory.ee + number, bytes, count) == 0, "eeprom");
  } else if (strncmp(line, "UART ", 5) == 0) {
    const char *found = strstr(output + output_position, line + 5);
    report(found != NULL, "'%s' has been printed", line + 5);
    if (found) output_position = found - output + strlen(line + 5);
  } else if (strncmp(line, "UART_NOT ", 9) == 0) {
    report(strstr(output, line + 9) == NULL, "'%s' hasn't been printed", line + 9);
  } else if (sscanf(line, "LCD %u", &number) == 1 && strlen(line) > 6) {
    static const uint8_t start[] = {0x00, 0x40, 0x14, 0x54};
    const char *text = line + 6;  // may start with spaces
    report(memcmp(lcd.vram + start[number & 3], text, strlen(text)) == 0, "display: '%.20s'",
           (const char *) lcd.vram + start[number & 3]);
  } else if (is_capital(line[0]) && is_capital(line[1]) && strcmp(line, "END") != 0 &&
             strncmp(line, "FAIL", 4) != 0) {
    report(0, "unknown command");
  }
}

static int is_example;

static void on_uart(struct avr_irq_t *irq, uint32_t value, void *param) {
  (void) irq, (void) param;
  if (is_example) {
    if (output_length < sizeof(output) - 1) output[output_length++] = value;
    return;
  }
  if (expect_position < expect_count) {
    if (expect[expect_position] != value) {
      printf("uart: byte %u is %02X, expected %02X\n", expect_position, (unsigned) value,
             expect[expect_position]);
      expect_errors++;
    }
    if (++expect_position == expect_count) report(expect_errors == 0, "uart");
    return;
  }
  if (value != '\n') {
    if ((value < ' ' && value != '\r' && value != '\t') || value == 0x7F) {
      report(0, "unexpected byte %02X", (unsigned) value);
    }
    if (length < sizeof(text) - 1) text[length++] = value;
    return;
  }
  text[length] = 0;
  length = 0;
  puts(text);
  snprintf(line, sizeof(line), "%s", text);
  command();
}

// ---------------------------------------------------------------- script
static FILE *script;
static double next_ms;
static char next_command[1024];

// Returns 0 at the end of the script.
static int read_command(void) {
  char buffer[1024];
  while (fgets(buffer, sizeof(buffer), script)) {
    buffer[strcspn(buffer, "\r\n")] = 0;
    int used;
    if (sscanf(buffer, "%lf %n", &next_ms, &used) != 1) continue;  // comments and settings
    snprintf(next_command, sizeof(next_command), "%s", buffer + used);
    return 1;
  }
  return 0;
}

static avr_cycle_count_t on_script(avr_t *a, avr_cycle_count_t when, void *param) {
  (void) a, (void) when, (void) param;
  while (micros() >= next_ms * 1000) {
    strcpy(line, next_command);
    command();
    if (!read_command()) {
      puts("END");
      fflush(stdout);
      exit(0);
    }
  }
  return next_ms / 1000 * avr->frequency + 1;
}

static int is_asleep;

// Replaces the default implementation, which waits in real time.
static void on_sleep(avr_t *a, avr_cycle_count_t cycles) {
  if (is_asleep) return;
  is_asleep = 1;
  // "If the adc is enabled, a conversion starts automatically when this mode is entered."
  const avr_io_addr_t adcsra = 0x7A;
  const int is_idle_or_noise_reduction = (a->data[0x53] >> 1 & 7) <= 1;  // SMCR
  if (is_idle_or_noise_reduction && (a->data[adcsra] & 0xC0) == 0x80) {
    const avr_io_addr_t io = AVR_DATA_TO_IO(adcsra);
    // Doesn't write a 1 to ADIF, which would clear it.
    a->io[io].w.c(a, adcsra, (a->data[adcsra] | 0x40) & ~0x10, a->io[io].w.param);
    // simavr is going to add those cycles, but they don't include the conversion.
    a->cycle -= cycles;
  }
}

int main(int argc, char **argv) {
  if (argc != 3 && argc != 4) return 2;
  static elf_firmware_t firmware;
  if (elf_read_firmware(argv[1], &firmware)) return 2;
  avr = avr_make_mcu_by_name("atmega328p");
  if (!avr) return 2;
  avr_init(avr);
  avr_load_firmware(avr, &firmware);
  avr->frequency = atol(argv[2]);
  avr->sleep = on_sleep;
  avr->vcc = avr->avcc = avr->aref = 5000;

  uint32_t flags = 0;  // disable the output of simavr
  avr_ioctl(avr, AVR_IOCTL_UART_SET_FLAGS('0'), &flags);
  uart_input = avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_INPUT);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('0'), UART_IRQ_OUTPUT), on_uart, NULL);

  spi_input = avr_io_getirq(avr, AVR_IOCTL_SPI_GETIRQ(0), SPI_IRQ_INPUT);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_SPI_GETIRQ(0), SPI_IRQ_OUTPUT), on_spi, NULL);

  repair_twi();
  static i2c_eeprom_t eeprom;
  i2c_eeprom_init(avr, &eeprom, 0x50 << 1, 1, NULL, 256);
  i2c_eeprom_attach(avr, &eeprom, AVR_IOCTL_TWI_GETIRQ(0));

  hd44780_init(avr, &lcd, 20, 4);
  for (int i = 0; i < 4; i++) {
    avr_connect_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('C'), i), lcd.irq + IRQ_HD44780_D4 + i);
  }
  avr_connect_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('C'), 4), lcd.irq + IRQ_HD44780_E);
  avr_connect_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('C'), 5), lcd.irq + IRQ_HD44780_RS);

  for (int port = 0; port < 3; port++) {
    for (int bit = 0; bit < 8; bit++) {
      avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B' + port), bit), on_pin,
                              &pins[port][bit]);
    }
  }

  if (argc == 4) {
    is_example = 1;
    script = fopen(argv[3], "r");
    if (!script || !read_command()) return 2;
    on_script(avr, 0, NULL);
    avr_cycle_timer_register(avr, next_ms / 1000 * avr->frequency + 1, on_script, NULL);
  }

  int state = cpu_Running;
  while (state != cpu_Done && state != cpu_Crashed && avr->cycle < 60ULL * avr->frequency) {
    state = avr_run(avr);
    if (state == cpu_Running) is_asleep = 0;
  }
  if (expect_position < expect_count) {
    printf("FAIL uart: %u bytes missing\n", expect_count - expect_position);
  }
  printf("%.*s\n", (int) length, text);
  return state == cpu_Done ? 0 : 1;
}
