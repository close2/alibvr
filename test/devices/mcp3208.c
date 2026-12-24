// MCP3208: an analog to digital converter with 12 bits.
//   MCP3208 C0 2000   slave select, and the value of all channels (decimal)
#include "simulator.h"

static unsigned value;
static int position, is_started;

static void on_select(int is_selected, void *param) {
  (void) is_selected, (void) param;
  position = 0;
}

// 5 zeros, start, single ended, 3 bits channel, pause, 0, 12 bits
static int on_byte(uint8_t c, void *param) {
  (void) param;
  if (position == 0) is_started = (c & 0xFE) == 6;
  // The upper 3 bits of the second byte aren't defined
  const uint8_t reply = position == 1 ? 0xE0 | value >> 8 : position == 2 ? value : 0xFF;
  position++;
  return is_started ? reply : 0xFF;
}

static int command(const char *line) {
  char pin[4];
  static int is_connected;
  if (sscanf(line, "MCP3208 %2s %u", pin, &value) != 2) return 0;
  if (!is_connected) spi_device(pin, on_select, on_byte, NULL);
  is_connected = 1;
  return 1;
}
DEVICE(command)
