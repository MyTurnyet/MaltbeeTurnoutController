#pragma once

#include "domain/TurnoutId.h"
#include "domain/Orientation.h"

class TurnoutConfig
{
public:
    TurnoutConfig(TurnoutId id, int outputPin, Orientation orientation)
        : id_(id), outputPin_(outputPin), orientation_(orientation)
    {
    }

    TurnoutId id() const
    {
        return id_;
    }

    int outputPin() const
    {
        return outputPin_;
    }

    Orientation orientation() const
    {
        return orientation_;
    }

    bool operator==(const TurnoutConfig& other) const
    {
        return id_ == other.id_ && outputPin_ == other.outputPin_
            && orientation_.isInverted() == other.orientation_.isInverted();
    }

    bool operator!=(const TurnoutConfig& other) const
    {
        return !(*this == other);
    }

private:
    TurnoutId id_;
    int outputPin_;
    Orientation orientation_;
};
