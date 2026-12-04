#pragma once

#include <array>

namespace TurnoutPins
{
inline constexpr int kUnwired = -1;

// GPIOs available for turnout direction outputs on the MTC main board.
inline constexpr std::array<int, 12> kOutput{4, 13, 14, 16, 17, 18, 19, 25, 26, 27, 32, 33};
}
