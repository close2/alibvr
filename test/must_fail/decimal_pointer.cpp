// EXPECT: use of deleted function
#include "decimal.h"
int main() {
  const char* text = alibvr::text::decimal<1>(int16_t(251));  // The text doesn't exist any longer
  return *text;
}
