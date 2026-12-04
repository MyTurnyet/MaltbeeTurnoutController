#pragma once

#include "domain/TurnoutId.h"
#include "domain/TurnoutPosition.h"
#include "domain/Orientation.h"
#include "ports/DigitalOutput.h"
#include "ports/PositionReporter.h"

class Turnout
{
public:
    Turnout(TurnoutId id,
            DigitalOutput& output,
            Orientation orientation,
            PositionReporter& reporter)
        : id_(id),
          output_(output),
          orientation_(orientation),
          reporter_(reporter)
    {
    }

    void begin()
    {
        output_.write(orientation_.toLevel(commandedPosition_));
    }

    void begin(TurnoutPosition position)
    {
        commandedPosition_ = position;
        begin();
    }

    bool moveTo(TurnoutPosition position)
    {
        output_.write(orientation_.toLevel(position));
        if (position != commandedPosition_)
        {
            commandedPosition_ = position;
            reportCurrent();
            return true;
        }
        return false;
    }

    void reportCurrent()
    {
        reporter_.report(id_, commandedPosition_);
    }

    TurnoutId id() const
    {
        return id_;
    }

private:
    TurnoutId id_;
    DigitalOutput& output_;
    Orientation orientation_;
    PositionReporter& reporter_;
    TurnoutPosition commandedPosition_ = TurnoutPosition::closed();
};
