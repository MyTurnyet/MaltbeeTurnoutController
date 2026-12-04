#pragma once

#include "domain/NodeId.h"
#include "domain/Duration.h"
#include "domain/Level.h"

class BlinkOutIdentifier
{
public:
    BlinkOutIdentifier(NodeId id, Duration onDuration, Duration offDuration, Duration pauseDuration)
        : id_(id), onDuration_(onDuration), offDuration_(offDuration), pauseDuration_(pauseDuration)
    {
    }

    Level levelAt(Duration elapsed) const
    {
        const auto t = elapsed.milliseconds() % cycleDuration().milliseconds();

        if (t >= blinkingDurationMs())
        {
            return Level::Low;
        }

        const auto withinBlink = t % blinkPeriodMs();
        return withinBlink < onDuration_.milliseconds() ? Level::High : Level::Low;
    }

    Duration cycleDuration() const
    {
        return Duration(blinkingDurationMs() + pauseDuration_.milliseconds());
    }

private:
    uint32_t blinkPeriodMs() const
    {
        return onDuration_.milliseconds() + offDuration_.milliseconds();
    }

    uint32_t blinkingDurationMs() const
    {
        return blinkPeriodMs() * static_cast<uint32_t>(id_.value());
    }

    NodeId id_;
    Duration onDuration_;
    Duration offDuration_;
    Duration pauseDuration_;
};
