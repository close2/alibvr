// EXPECT: The eeprom only has 1024 bytes
#include "eeprom.h"
int main() { alibvr::eeprom::Variable<uint32_t, 65533>::save(1); }  // The end is 3 with 16 bits
