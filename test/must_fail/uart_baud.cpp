// EXPECT: This baud rate isn.t possible
#include "uart.h"
int main() { alibvr::uart::Uart<{.baud = 115200}>::init(); }
