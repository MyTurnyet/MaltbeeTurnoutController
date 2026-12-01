#pragma once

#include <array>

namespace TurnoutPins
{
inline constexpr int kUnwired = -1;

// GPIOs available for turnout wiring on the MTC main board. Feedback also
// supports the ESP32's input-only pins, which have external pull-ups.
inline constexpr std::array<int, 12> kOutput{4, 13, 14, 16, 17, 18, 19, 25, 26, 27, 32, 33};
inline constexpr std::array<int, 16> kFeedback{4, 13, 14, 16, 17, 18, 19, 25, 26, 27, 32, 33, 34, 35, 36, 39};
}
