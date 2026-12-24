// EXPECT: All rows must have the same length
#include "ssd1306.h"
constexpr auto broken = alibvr::ssd1306::image("###", "##");
int main() {}
