#include "check.h"
#include "experimental/modbus.h"

uint16_t reg = 0x1234, writes, other_writes;
bool coil;

MODBUS_DATA(Reg, _modbus::Register, 0x0102) {
  if (read_or_write == _modbus::Write) { reg = value; writes++; }
  return reg;
}
MODBUS_DATA(Coil, _modbus::Coil, 0x0002) {
  if (read_or_write == _modbus::Write) { coil = value; other_writes++; }
  return coil;
}

uint8_t resets;
struct Connection {
  static void reset() { resets++; }
  static void tx_start() {}
};
typedef Modbus<7, _task_list::TaskList<Reg, Coil>, Connection> M;

uint8_t reply[8], reply_size;

template <typename... Bytes>
void send(Bytes... bytes) {
  resets = 0;
  M::reset();
  (M::rx(bytes), ...);
  M::process();
  if (M::is_enabled()) M::run<uint8_t>(0);
  reply_size = 0;
  while (!M::tx_is_empty()) reply[reply_size++] = M::tx_pop();
}

template <typename... Bytes>
bool replied(Bytes... bytes) {
  uint8_t i = 0;
  return reply_size == sizeof...(bytes) && (... && (reply[i++] == uint8_t(bytes)));
}

int main() {
  check::begin();
  send(7, 3, 0x01, 0x02, 0, 1);
  check::equal("read register", replied(7, 3, 2, 0x12, 0x34), true);
  send(7, 6, 0x01, 0x02, 0xAB, 0xCD);
  check::equal("write register: echo", replied(7, 6, 0x01, 0x02, 0xAB, 0xCD), true);
  check::equal("write register: value", reg, 0xABCD);
  check::equal("write register: once", writes, 1);
  send(7, 5, 0, 2, 0xFF, 0);
  check::equal("write coil", coil, true);
  send(7, 1, 0, 2, 0, 1);
  check::equal("read coil", replied(7, 1, 1, 1), true);
  send(7, 3, 9, 9, 0, 1);
  check::equal("unknown address: exception 2", replied(7, 0x83, 2), true);
  send(7, 0x55, 9, 9, 0, 1);
  check::equal("unknown function: exception 1", replied(7, 0xD5, 1), true);
  send(7, 3, 0x01, 0x02, 0, 2);
  check::equal("two values: exception 2", replied(7, 0x83, 2), true);

  writes = 0;
  send(0, 6, 0x01, 0x02, 0, 5);
  check::equal("broadcast: written", writes, 1);
  check::equal("broadcast: no reply", reply_size, 0);

  // The buffer still contains the previous message.
  writes = 0;
  send(7, 6);
  check::equal("short frame: not executed", writes, 0);
  check::equal("short frame: no reply", reply_size, 0);
  check::equal("short frame: connection reset", resets, 1);
  send(7, 6, 0x01, 0x02, 0, 9, 9);
  check::equal("long frame: not executed", writes, 0);
  check::equal("long frame: no reply", reply_size, 0);
  check::equal("coil only written once", other_writes, 1);
  check::end();
}
