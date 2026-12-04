#pragma once

#include <string>

#include "domain/TurnoutPosition.h"

class DirectionRecovery
{
public:
    virtual ~DirectionRecovery() = default;
    virtual std::string status() = 0;
    virtual std::string stage(int channel, TurnoutPosition direction) = 0;
    virtual std::string reset() = 0;
};
