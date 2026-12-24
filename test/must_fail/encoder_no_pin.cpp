// EXPECT: Set both pins of the encoder
#include "encoder.h"
int main() { alibvr::encoder::Encoder<{.a = PIN_C0()}>::init(); }
