// A nRF24L01+, and the other side of the radio link.  Written with the datasheet (product
// specification v1.0).
//   NRF24 C0 B1 C1            connects ce, csn and irq
// All numbers of the following commands are hexadecimal:
//   RADIO ANSWER 2            the other side acknowledges after 2 lost packets
//   RADIO SILENT              nobody acknowledges
//   RADIO SENT C1C2C3 3 = 01 02   the last packet: address, how often it was sent, bytes
//   RADIO PACKET C1C2C3 = 01 02   somebody sends a packet, which must be received
//   RADIO LOST C1C2C3 = 01 02     the same, but it must not be received
//   RADIO REGISTER 5 4C       compares a register
//   RADIO STATE off           off, standby, rx or tx
//   RADIO OLD                 a radio, in which FEATURE has to be unlocked
//   RADIO BROKEN              answers a size of 40 for the next packet
//   RADIO DISCONNECTED        doesn't answer any longer (MISO is always high)
//   RADIO SHORT 1             MISO is always low (1) or normal (0)
#include <stdlib.h>

#include "simulator.h"

enum { CONFIG, EN_AA, EN_RXADDR, SETUP_AW, SETUP_RETR, RF_CH, RF_SETUP, STATUS,
       RX_ADDR_P0 = 0x0A, TX_ADDR = 0x10, RX_PW_P0, FIFO_STATUS = 0x17, DYNPD = 0x1C, FEATURE };
enum { PRIM_RX = 1, PWR_UP = 2, EN_CRC = 8, MAX_RT = 0x10, TX_DS = 0x20, RX_DR = 0x40 };

typedef struct {
  uint8_t bytes[32];
  unsigned size, pipe;
} packet_t;

// Reset values.  The addresses are stored in reverse order: the first byte is the lowest.
static uint8_t registers[0x20] = {0x08, 0x3F, 0x03, 0x03, 0x03, 0x02, 0x0E, 0x0E};
static uint8_t address_p0[5] = {0xE7, 0xE7, 0xE7, 0xE7, 0xE7};
static uint8_t address_p1[5] = {0xC2, 0xC2, 0xC2, 0xC2, 0xC2};
static uint8_t address_tx[5] = {0xE7, 0xE7, 0xE7, 0xE7, 0xE7};
// All other bits are reserved, and "only 0 is allowed".
static const uint8_t writable[0x20] = {
  [CONFIG] = 0x7F, [EN_AA] = 0x3F, [EN_RXADDR] = 0x3F, [SETUP_AW] = 0x03, [SETUP_RETR] = 0xFF,
  [RF_CH] = 0x7F, [RF_SETUP] = 0xBE, [STATUS] = 0x70, [0x0C] = 0xFF, [0x0D] = 0xFF, [0x0E] = 0xFF,
  [0x0F] = 0xFF, [0x11] = 0x3F, [0x12] = 0x3F, [0x13] = 0x3F, [0x14] = 0x3F, [0x15] = 0x3F,
  [0x16] = 0x3F, [DYNPD] = 0x3F, [FEATURE] = 0x07};

static packet_t rx[3], tx[3], last_sent;
static unsigned rx_count, tx_count, last_tries;
static uint8_t last_address[5];

static char ce_pin[4], csn_pin[4], irq_pin[4];
static int ce, is_sending, is_locked, is_broken, is_disconnected, is_short;
static int lost_packets = -1;  // -1: nobody answers
static double ce_changed, powered_up, mode_changed;

static uint8_t command_, buffer[64];
static unsigned position;

static double air_time(unsigned bytes) {
  const double kbits = registers[RF_SETUP] & 0x20 ? 250 : registers[RF_SETUP] & 0x08 ? 2000 : 1000;
  return ((1 + registers[SETUP_AW] + 2 + bytes + 2) * 8 + 9) * 1000 / kbits;
}

static uint8_t status(void) {
  return (registers[STATUS] & 0x70) | (rx_count ? rx[0].pipe : 7) << 1 | (tx_count == 3);
}

static uint8_t fifo_status(void) {
  return (tx_count == 3) << 5 | (tx_count == 0) << 4 | (rx_count == 3) << 1 | (rx_count == 0);
}

static void update_irq(void) {
  if (irq_pin[0]) set_pin(irq_pin, !(registers[STATUS] & ~registers[CONFIG] & 0x70));
}

static void try_to_send(void *param);

static void sent(void *param) {
  (void) param;
  is_sending = 0;
  const unsigned retries = registers[SETUP_RETR] & 0x0F;
  if (registers[EN_AA] & 1) {
    const unsigned width = registers[SETUP_AW] + 2;
    if (!(registers[EN_RXADDR] & 1) || memcmp(address_p0, address_tx, width) != 0) {
      report(0, "nrf24: pipe 0 can't receive the acknowledgement");
    }
  }
  last_sent = tx[0];
  memcpy(last_address, address_tx, 5);
  if ((registers[EN_AA] & 1) && (lost_packets < 0 || (unsigned) lost_packets > retries)) {
    last_tries = retries + 1;
    registers[STATUS] |= MAX_RT;  // The packet stays in the fifo
  } else {
    last_tries = registers[EN_AA] & 1 ? lost_packets + 1 : 1;
    registers[STATUS] |= TX_DS;
    tx_count--;
    memmove(&tx[0], &tx[1], tx_count * sizeof(tx[0]));
  }
  update_irq();
  try_to_send(NULL);
}

static void try_to_send(void *param) {
  (void) param;
  if (is_sending || !tx_count || !ce || !(registers[CONFIG] & PWR_UP) || registers[CONFIG] & PRIM_RX) return;
  if (registers[STATUS] & MAX_RT) return;  // "must be cleared to enable further communication"
  is_sending = 1;
  mode_changed = micros();
  double time = 130 + air_time(tx[0].size);
  if (registers[EN_AA] & 1) {
    const unsigned retries = registers[SETUP_RETR] & 0x0F;
    const double delay = 250 * ((registers[SETUP_RETR] >> 4) + 1);
    const double ack = 130 + air_time(0);
    if (delay < ack) report(0, "nrf24: the acknowledgement needs %.0f us", ack);
    if (lost_packets < 0 || (unsigned) lost_packets > retries) time = (retries + 1) * (time + delay);
    else time = lost_packets * (time + delay) + time + ack;
  }
  after_us(time, sent, NULL);
}

static const char *state(void) {
  if (!(registers[CONFIG] & PWR_UP)) return "off";
  if (is_sending) return "tx";
  if (!ce) return "standby";
  return registers[CONFIG] & PRIM_RX ? "rx" : "standby";
}

static void on_ce(int value, void *param) {
  (void) param;
  const double now = micros();
  if (value) {
    if (!(registers[CONFIG] & PWR_UP)) report(0, "nrf24: ce is high in power down");
    if (now - powered_up < 1500) report(0, "nrf24: only %.0f us after power up", now - powered_up);
  } else if (now - ce_changed < 10 - 0.01) {
    report(0, "nrf24: ce was only high for %.1f us", now - ce_changed);
  }
  ce = value;
  ce_changed = mode_changed = now;
  try_to_send(NULL);
}

static void on_select(int is_selected, void *param);

// Called at the end of a command
static void write_register(uint8_t number, unsigned count) {
  const unsigned width = registers[SETUP_AW] + 2;
  if (ce && number != STATUS) report(0, "nrf24: register %02X is written while ce is high", number);
  if (is_sending) report(0, "nrf24: register %02X is written while sending", number);
  uint8_t *address = number == RX_ADDR_P0 ? address_p0 : number == RX_ADDR_P0 + 1 ? address_p1 :
                     number == TX_ADDR ? address_tx : NULL;
  if (address) {
    if (count != width) report(0, "nrf24: address with %u bytes", count);
    memcpy(address, buffer, count < 5 ? count : 5);
    return;
  }
  if (count != 1) report(0, "nrf24: %u bytes for register %02X", count, number);
  const uint8_t value = buffer[0];
  if (value & ~writable[number]) report(0, "nrf24: register %02X = %02X uses reserved bits", number, value);
  switch (number) {
    case STATUS:
      registers[STATUS] &= ~(value & 0x70);
      break;
    case CONFIG:
      if (value & PWR_UP && !(registers[CONFIG] & PWR_UP)) powered_up = micros();
      registers[CONFIG] = value;
      mode_changed = micros();
      break;
    case FEATURE:
    case DYNPD:
      if (is_locked) break;
      registers[number] = value;
      if (number == DYNPD && value && (!(registers[FEATURE] & 4) || (value & ~registers[EN_AA]))) {
        report(0, "nrf24: dynamic payloads need EN_DPL and EN_AA");
      }
      break;
    default:
      registers[number] = value;
      if (number == SETUP_AW && (value < 1 || value > 3)) report(0, "nrf24: illegal address width");
      if (number == RF_SETUP && (value & 0x28) == 0x28) report(0, "nrf24: illegal data rate");
  }
}

static void finish(unsigned count) {  // The number of bytes after the command
  if ((command_ & 0xE0) == 0x20) {
    write_register(command_ & 0x1F, count);
  } else if (command_ == 0xA0) {
    if (count < 1 || count > 32) report(0, "nrf24: packet with %u bytes", count);
    if (tx_count == 3) {
      report(0, "nrf24: tx fifo is full");
    } else {
      memcpy(tx[tx_count].bytes, buffer, 32);
      tx[tx_count++].size = count;
    }
  } else if (command_ == 0x61) {
    if (!rx_count) {
      report(0, "nrf24: the rx fifo is empty");
    } else {
      if (count != rx[0].size) report(0, "nrf24: %u of %u bytes were read", count, rx[0].size);
      rx_count--;
      memmove(&rx[0], &rx[1], rx_count * sizeof(rx[0]));
    }
  } else if (command_ == 0x50) {
    if (count != 1 || buffer[0] != 0x73) report(0, "nrf24: wrong ACTIVATE");
    is_locked = 0;
  } else if (command_ == 0xE1) {
    if (is_sending) report(0, "nrf24: tx fifo is cleared while sending");
    tx_count = 0;
  } else if (command_ == 0xE2) {
    rx_count = 0;
    is_broken = 0;
  } else if (command_ != 0x60 && command_ != 0xFF && command_ >= 0x20) {
    report(0, "nrf24: unknown command %02X", command_);
  }
  update_irq();
  try_to_send(NULL);
}

static void on_select(int is_selected, void *param) {
  (void) param;
  if (is_disconnected || is_short) return;
  if (!is_selected) {
    if (position) finish(position - 1);
    return;
  }
  position = 0;
  const double now = micros();
  if (now < 100000) report(0, "nrf24: only %.0f us after the start", now);
  if (ce && now - ce_changed < 4) report(0, "nrf24: csn is low %.1f us after ce", now - ce_changed);
  const uint8_t spcr = avr->data[0x4C], double_speed = avr->data[0x4D] & 1;
  if (spcr & 0x2C) report(0, "nrf24: needs mode 0, and the highest bit first");
  static const unsigned divisors[] = {4, 16, 64, 128};
  if (avr->frequency / (divisors[spcr & 3] >> double_speed) > 10000000) report(0, "nrf24: spi is too fast");
}

static int on_byte(uint8_t c, void *param) {
  (void) param;
  if (is_disconnected) return 0xFF;
  if (is_short) return 0;
  const unsigned i = position++;
  if (i == 0) {
    command_ = c;
    memset(buffer, 0, sizeof(buffer));
    return status();
  }
  if (i <= sizeof(buffer)) buffer[i - 1] = c;
  if (command_ < 0x20) {
    if (command_ == FIFO_STATUS) return fifo_status();
    if (command_ == STATUS) return status();
    if (command_ == RX_ADDR_P0) return address_p0[(i - 1) % 5];
    if (command_ == RX_ADDR_P0 + 1) return address_p1[(i - 1) % 5];
    if (command_ == TX_ADDR) return address_tx[(i - 1) % 5];
    return registers[command_];
  }
  if (command_ == 0x60) return is_broken ? 40 : rx_count ? rx[0].size : 0;
  if (command_ == 0x61) return rx_count && i <= 32 ? rx[0].bytes[i - 1] : 0;
  return 0;
}

// Returns NULL if the packet was received.
static const char *incoming(const uint8_t *address, const packet_t *packet) {
  const unsigned width = registers[SETUP_AW] + 2;
  if (strcmp(state(), "rx") != 0) return "the radio isn't listening";
  if (micros() - mode_changed < 130) return "the radio isn't ready yet";
  for (unsigned pipe = 0; pipe < 6; pipe++) {
    if (!(registers[EN_RXADDR] >> pipe & 1)) continue;
    const uint8_t *own = pipe == 0 ? address_p0 : address_p1;
    const uint8_t lowest = pipe < 2 ? own[0] : registers[RX_ADDR_P0 + pipe];
    if (address[0] != lowest || memcmp(address + 1, own + 1, width - 1) != 0) continue;
    if (!(registers[DYNPD] >> pipe & 1) && registers[RX_PW_P0 + pipe] != packet->size) return "wrong size";
    if (rx_count == 3) return "the fifo is full";
    rx[rx_count] = *packet;
    rx[rx_count++].pipe = pipe;
    registers[STATUS] |= RX_DR;
    update_irq();
    return NULL;
  }
  return "wrong address";
}

static void parse_address(const char *text, uint8_t *address) {
  unsigned long long value = strtoull(text, NULL, 16);
  for (int i = 0; i < 5; i++) address[i] = value >> (8 * i);
}

static int radio(const char *line) {
  unsigned number, value;
  char text[16];
  uint8_t address[5];
  packet_t packet;
  const char *equal = strchr(line, '=');
  if (equal) packet.size = parse_bytes(equal + 1, packet.bytes, 32);
  if (sscanf(line, "ANSWER %x", &number) == 1) {
    lost_packets = number;
  } else if (strcmp(line, "SILENT") == 0) {
    lost_packets = -1;
  } else if (sscanf(line, "SENT %15s %x", text, &number) == 2) {
    parse_address(text, address);
    report(memcmp(address, last_address, registers[SETUP_AW] + 2) == 0 && number == last_tries &&
           last_sent.size == packet.size && memcmp(last_sent.bytes, packet.bytes, packet.size) == 0,
           "%u bytes to %02X%02X%02X%02X%02X, %u times", last_sent.size, last_address[4],
           last_address[3], last_address[2], last_address[1], last_address[0], last_tries);
  } else if (sscanf(line, "PACKET %15s", text) == 1) {
    parse_address(text, address);
    const char *error = incoming(address, &packet);
    report(!error, "%s", error ? error : "received");
  } else if (sscanf(line, "LOST %15s", text) == 1) {
    parse_address(text, address);
    const char *error = incoming(address, &packet);
    report(error != NULL, "%s", error ? error : "received");
  } else if (sscanf(line, "REGISTER %x %x", &number, &value) == 2) {
    report(registers[number & 0x1F] == value, "register %02X is %02X", number, registers[number & 0x1F]);
  } else if (sscanf(line, "STATE %15s", text) == 1) {
    report(strcmp(state(), text) == 0, "state: %s", state());
  } else if (strcmp(line, "OLD") == 0) {
    is_locked = 1;
    registers[FEATURE] = registers[DYNPD] = 0;
  } else if (strcmp(line, "BROKEN") == 0) {
    is_broken = 1;
  } else if (strcmp(line, "DISCONNECTED") == 0) {
    is_disconnected = 1;
  } else if (sscanf(line, "SHORT %x", &number) == 1) {
    is_short = number;
  } else {
    report(0, "unknown command");
  }
  return 1;
}

static int command(const char *line) {
  if (strncmp(line, "RADIO ", 6) == 0) return radio(line + 6);
  if (sscanf(line, "NRF24 %2s %2s %2s", ce_pin, csn_pin, irq_pin) < 2) return 0;
  spi_device(csn_pin, on_select, on_byte, NULL);
  on_pin_change(ce_pin, on_ce, NULL);
  update_irq();
  return 1;
}
DEVICE(command)
