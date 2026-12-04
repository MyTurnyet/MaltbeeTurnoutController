#pragma once

#include <optional>
#include <string>

#include "domain/TurnoutPosition.h"

class PayloadCodec
{
public:
    static std::string encode(TurnoutPosition position)
    {
        return (position == TurnoutPosition::closed()) ? "CLOSED" : "THROWN";
    }

    static std::optional<TurnoutPosition> decode(const std::string& payload)
    {
        if (payload == "CLOSED")
        {
            return TurnoutPosition::closed();
        }

        if (payload == "THROWN")
        {
            return TurnoutPosition::thrown();
        }

        return std::nullopt;
    }
};
