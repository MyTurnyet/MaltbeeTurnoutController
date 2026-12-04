#pragma once

#include <algorithm>
#include <optional>

#include "domain/BlinkOutIdentifier.h"
#include "domain/FlashBurst.h"
#include "domain/Instant.h"
#include "domain/SteadyBlinker.h"

// Normal-mode status LED. Wireless setup has its own indicator.
class StatusLedArbiter
{
public:
    explicit StatusLedArbiter(NodeId id)
        : identifier_(id, Duration(200), Duration(200), Duration(1000)),
          identifyDuration_(wholeGroupDuration(identifier_.cycleDuration()))
    {
    }

    Level update(Instant now, bool collision, bool identifyRequested, bool directionChanged)
    {
        if (collision)
        {
            identifyStart_.reset();
            activityStart_.reset();
            return collisionBlinker_.levelAt(now - Instant(0));
        }
        if (identifyRequested)
        {
            identifyStart_ = now;
        }
        if (directionChanged)
        {
            activityStart_ = now;
        }

        const auto identifyElapsed = activeElapsed(identifyStart_, now, identifyDuration_);
        const auto activityElapsed = activeElapsed(activityStart_, now, activityFlashes_.duration());
        if (identifyElapsed)
        {
            return identifier_.levelAt(*identifyElapsed);
        }
        if (activityElapsed)
        {
            return activityFlashes_.levelAt(*activityElapsed);
        }
        return Level::Low;
    }

private:
    static Duration wholeGroupDuration(Duration cycle)
    {
        constexpr uint32_t kTargetDurationMs = 5000;
        const auto groups = std::max<uint32_t>(1, kTargetDurationMs / cycle.milliseconds());
        return Duration(groups * cycle.milliseconds());
    }

    static std::optional<Duration> activeElapsed(std::optional<Instant>& start, Instant now, Duration span)
    {
        if (start)
        {
            const auto elapsed = now - *start;
            if (elapsed < span)
            {
                return elapsed;
            }
            start.reset();
        }
        return std::nullopt;
    }

    BlinkOutIdentifier identifier_;
    const Duration identifyDuration_;
    SteadyBlinker collisionBlinker_{Duration(250)};
    FlashBurst activityFlashes_{Duration(80), Duration(80), 3};
    std::optional<Instant> identifyStart_;
    std::optional<Instant> activityStart_;
};
