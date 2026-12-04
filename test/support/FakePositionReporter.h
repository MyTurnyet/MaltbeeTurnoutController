#pragma once

#include <vector>

#include "ports/PositionReporter.h"

struct ReportedPosition
{
    TurnoutId id;
    TurnoutPosition position;
};

class FakePositionReporter : public PositionReporter
{
public:
    void report(TurnoutId id, TurnoutPosition position) override
    {
        reports_.push_back(ReportedPosition{id, position});
    }

    const std::vector<ReportedPosition>& reports() const
    {
        return reports_;
    }

private:
    std::vector<ReportedPosition> reports_;
};
