// EXPECT: The eeprom only has 1024 bytes
#include "eeprom.h"
int main() { alibvr::eeprom::Variable<uint8_t, 1022>::save(1); }
