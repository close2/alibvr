#pragma once

#include "clock_select.h"


namespace alibvr::internal::clock_prescale {
  inline constexpr auto Prescale = alibvr::internal::clock_select::ClockSelect::Clock64;
}
