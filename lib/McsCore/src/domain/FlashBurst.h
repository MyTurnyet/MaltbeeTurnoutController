#pragma once

#include "domain/Duration.h"
#include "domain/Level.h"

// One-shot burst of flashCount on/off blinks, then stays dark forever -
// unlike BlinkOutIdentifier, there is no pause-and-repeat. A fresh trigger
// restarts it by resetting the caller's elapsed time.
class FlashBurst
{
public:
    FlashBurst(Duration onDuration, Duration offDuration, int flashCount)
        : onDuration_(onDuration), offDuration_(offDuration), flashCount_(flashCount)
    {
    }

    Level levelAt(Duration elapsed) const
    {
        if (elapsed >= duration())
        {
            return Level::Low;
        }

        const auto withinCycle = elapsed.milliseconds() % cycleMs();
        return withinCycle < onDuration_.milliseconds() ? Level::High : Level::Low;
    }

    Duration duration() const
    {
        return Duration(cycleMs() * static_cast<uint32_t>(flashCount_));
    }

private:
    uint32_t cycleMs() const
    {
        return onDuration_.milliseconds() + offDuration_.milliseconds();
    }

    Duration onDuration_;
    Duration offDuration_;
    int flashCount_;
};
