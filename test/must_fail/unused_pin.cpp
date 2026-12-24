// EXPECT: 'PORT' is not a member of
#include "ports.h"
int main() { PIN_UNUSED::PORT = 1; }
