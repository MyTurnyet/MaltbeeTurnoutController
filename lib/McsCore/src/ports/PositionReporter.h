#pragma once

#include "domain/TurnoutId.h"
#include "domain/TurnoutPosition.h"

class PositionReporter
{
public:
    virtual ~PositionReporter() = default;
    virtual void report(TurnoutId id, TurnoutPosition position) = 0;
};
