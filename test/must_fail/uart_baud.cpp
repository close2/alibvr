// EXPECT: This baud rate isn.t possible
#include "uart.h"
int main() { alibvr::uart::Uart<alibvr::uart::Config{.baud = 115200}>::init(); }
