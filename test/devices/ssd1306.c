// An oled display with an SSD1306 or SH1106 controller.  All numbers are hexadecimal,
// unless noted otherwise.
//   OLED 3C 64             connects an SSD1306 with 64 (or 32) rows (decimal)
//   OLED 3C 64 SH1106
//   OLED SHOW              prints the visible pixels
//   OLED RAM 2 0A = 01 02  compares the memory: page, first column = expected
//   OLED LIT 12            the number of visible bright pixels (decimal)
//   OLED PIXEL 5 6 1       x, y and value (decimal), as seen by the user
//   OLED STATE 1           is it on?
#include "simulator.h"

#define PAGES 8
#define WIDTH 132  // SSD1306: only 128 are used

static uint8_t ram[PAGES][WIDTH];
static int is_sh1106, width, rows, visible_rows;
static int page, column, mode;  // mode: 0 horizontal, 1 vertical, 2 page
static int first_column, last_column, first_page, last_page;
static int is_on, is_inverted, all_on, segment_remap, com_remap, start_line, offset, charge_pump;
static int multiplex, com_pins;
static double last_access;

static uint8_t command_bytes[8];
static unsigned command_size;

static void reset(void) {
  // Reset doesn't clear the memory: it contains random bytes.
  for (int p = 0; p < PAGES; p++) for (int c = 0; c < WIDTH; c++) ram[p][c] = p * 37 + c * 11 + 1;
  width = is_sh1106 ? 132 : 128;
  mode = 2;
  last_column = width - 1;
  last_page = 7;
  multiplex = 63;
  com_pins = 0x12;
}

// Returns the number of bytes of a command, 0 if it is unknown.
static unsigned size_of(uint8_t c) {
  if (c < 0x20 || (c >= 0x40 && c < 0x80) || (c >= 0xB0 && c < 0xB8)) return 1;
  switch (c) {
    case 0xA0: case 0xA1: case 0xA4: case 0xA5: case 0xA6: case 0xA7: case 0xAE: case 0xAF: case 0xE3:
    case 0xC0: case 0xC8:
      return 1;
    case 0x81: case 0xA8: case 0xD3: case 0xD5: case 0xD9: case 0xDA: case 0xDB:
      return 2;
    case 0x20: case 0x8D: return is_sh1106 ? 0 : 2;
    case 0x21: case 0x22: return is_sh1106 ? 0 : 3;
    case 0x2E: return is_sh1106 ? 0 : 1;
    case 0xAD: return is_sh1106 ? 2 : 0;
  }
  return is_sh1106 && c >= 0x30 && c < 0x34 ? 1 : 0;
}

static void execute(const uint8_t *b) {
  const uint8_t c = b[0];
  if (c < 0x10) column = (column & 0xF0) | c;
  else if (c < 0x20) column = (column & 0x0F) | (c & 0x0F) << 4;
  else if (c >= 0x40 && c < 0x80) start_line = c & 0x3F;
  else if (c >= 0xB0 && c < 0xB8) page = c & 7;
  if ((c < 0x20 || (c >= 0xB0 && c < 0xB8)) && mode != 2) report(0, "%02X needs page addressing", c);
  switch (c) {
    case 0x20: mode = b[1] & 3; if (b[1] > 2) report(0, "unknown addressing mode"); break;
    case 0x21: first_column = column = b[1]; last_column = b[2]; break;
    case 0x22: first_page = page = b[1]; last_page = b[2]; break;
    case 0x8D:
      if ((b[1] & ~4) != 0x10) report(0, "charge pump %02X", b[1]);
      charge_pump = b[1] == 0x14;
      if (is_on) report(0, "the charge pump must be set before the display is turned on");
      break;
    case 0xAD:
      if ((b[1] & ~1) != 0x8A) report(0, "dc-dc %02X", b[1]);
      charge_pump = b[1] == 0x8B;
      if (is_on) report(0, "dc-dc must be set while the display is off");
      break;
    case 0xA0: case 0xA1: segment_remap = c & 1; break;
    case 0xA4: case 0xA5: all_on = c & 1; break;
    case 0xA6: case 0xA7: is_inverted = c & 1; break;
    case 0xA8: multiplex = b[1]; if (b[1] < 15 || b[1] > 63) report(0, "multiplex %d", b[1]); break;
    case 0xAE: is_on = 0; break;
    case 0xAF: is_on = 1; if (!charge_pump) report(0, "turned on without charge pump"); break;
    case 0xC0: case 0xC8: com_remap = c >> 3 & 1; break;
    case 0xD3: offset = b[1] & 63; break;
    case 0xDA: com_pins = b[1]; if ((b[1] & ~0x30) != 0x02) report(0, "com pins %02X", b[1]); break;
    case 0xDB: if (b[1] & ~0x30 && !is_sh1106) report(0, "vcomh %02X", b[1]); break;
    case 0xD9: if (!(b[1] & 0xF) || !(b[1] >> 4)) report(0, "a precharge phase is 0"); break;
  }
}

static void write_data(uint8_t c) {
  if (column < width && page < PAGES) ram[page][column] = c;
  if (mode == 2) {
    // SSD1306: starts again at 0.  SH1106: stays at the end.
    if (++column >= width) column = is_sh1106 ? width : 0;
  } else if (mode == 0) {
    if (++column > last_column) {
      column = first_column;
      if (++page > last_page) page = first_page;
    }
  } else if (++page > last_page) {
    page = first_page;
    if (++column > last_column) column = first_column;
  }
}

// After the address: control byte, then data.  Control: Co D/C 0 0 0 0 0 0.
// Co = 1: only one byte follows, and then the next control byte.
static enum { Control, One, All } expected;
static int is_data;

static void start(int is_read, void *param) {
  (void) param;
  if (is_read) report(0, "reading isn't implemented");
  expected = Control;
}

static int write_byte(uint8_t c, void *param) {
  (void) param;
  last_access = micros();
  if (expected == Control) {
    if (c & 0x3F) report(0, "control byte %02X", c);
    is_data = c >> 6 & 1;
    expected = c & 0x80 ? One : All;
    return 1;
  }
  if (expected == One) expected = Control;
  if (is_data) {
    if (command_size) report(0, "data inside of a command");
    write_data(c);
    return 1;
  }
  command_bytes[command_size++] = c;
  const unsigned size = size_of(command_bytes[0]);
  if (size == 0) report(0, "unknown command %02X", c);
  if (command_size >= size) {
    if (size) execute(command_bytes);
    command_size = 0;
  }
  return 1;
}

static void stop(void *param) {
  (void) param;
  if (command_size) report(0, "incomplete command %02X", command_bytes[0]);
  command_size = 0;
}

static uint8_t read_byte(void *param) { (void) param; return 0xFF; }

static const twi_functions_t functions = {start, write_byte, read_byte, stop};

// The modules are soldered so that A1 and C8 show the first column on the left, and the
// first row at the top.  The SH1106 is centered.
static int pixel(int x, int y) {
  if (!is_on) return 0;
  if (all_on) return 1;
  const int c = segment_remap ? x : 127 - x;
  // The number of the common output, if the wires are in the order of the rows.
  const int r = com_remap ? y : visible_rows - 1 - y;
  const int line = (r + offset + start_line) & 63;
  const int value = ram[line / 8][c + (is_sh1106 ? 2 : 0)] >> (line % 8) & 1;
  return value ^ is_inverted;
}

static int command(const char *line) {
  char name[8] = "";
  int a, b, value, used;
  unsigned address;
  if (strncmp(line, "OLED ", 5) != 0) return 0;
  if (strcmp(line, "OLED SHOW") == 0) {
    for (int y = 0; y < visible_rows; y++) {
      for (int x = 0; x < 128; x++) putchar(pixel(x, y) ? '#' : '.');
      putchar('\n');
    }
  } else if (sscanf(line, "OLED RAM %x %x =%n", (unsigned *) &a, (unsigned *) &b, &used) == 2) {
    uint8_t bytes[WIDTH];
    const unsigned count = parse_bytes(line + used, bytes, sizeof(bytes));
    const int ok = count > 0 && a < PAGES && b + count <= WIDTH && memcmp(ram[a] + b, bytes, count) == 0;
    report(ok, "memory");
    for (unsigned i = 0; !ok && i < count; i++) printf(" %02X", ram[a][b + i]);
  } else if (sscanf(line, "OLED LIT %d", &a) == 1) {
    int count = 0;
    for (int y = 0; y < visible_rows; y++) for (int x = 0; x < 128; x++) count += pixel(x, y);
    report(count == a, "%d pixels", count);
  } else if (sscanf(line, "OLED PIXEL %d %d %d", &a, &b, &value) == 3) {
    report(pixel(a, b) == value, "pixel");
  } else if (sscanf(line, "OLED STATE %d", &a) == 1) {
    report(is_on == a, "on: %d", is_on);
    if (is_on) {
      report(multiplex == visible_rows - 1, "multiplex");
      report(com_pins == (visible_rows == 64 ? 0x12 : 0x02), "com pins");
    }
  } else if (sscanf(line, "OLED %x %d %7s", &address, &rows, name) >= 2) {
    visible_rows = rows;
    is_sh1106 = strcmp(name, "SH1106") == 0;
    reset();
    twi_device(address, &functions, NULL);
  } else {
    report(0, "unknown command");
  }
  return 1;
}
DEVICE(command)
