// EXPECT: The same address is used more than once
#include "modbus.h"
using namespace alibvr::modbus;
uint16_t many[4], one;
int main() { Slave<Config{}, Register<10, &many>, Register<13, &one>>::init(); }
