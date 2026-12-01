#pragma once

#include <optional>

#include "domain/TurnoutPosition.h"
#include "domain/TurnoutState.h"
#include "domain/Deadline.h"
#include "domain/Instant.h"
#include "domain/Duration.h"

class TurnoutMotion
{
public:
    TurnoutMotion(TurnoutPosition initialPosition, Duration movementTimeout, Duration settleDuration)
        : target_(initialPosition),
          movementTimeout_(movementTimeout),
          settleDuration_(settleDuration),
          motionState_(MotionState::AtRest)
    {
    }

    void commandTo(TurnoutPosition position, Instant now)
    {
        // A command matching where we're already settled is a no-op. Without
        // this, a retained MQTT status echoed back as an incoming command
        // (status and command share one topic, by design - see TopicScheme)
        // would restart motion, republish, and be echoed again forever.
        if (motionState_ == MotionState::AtRest && target_ == position)
        {
            return;
        }

        target_ = position;
        motionState_ = MotionState::Moving;
        movementDeadline_.arm(now, movementTimeout_);
        settleDeadline_.disarm();
    }

    void update(std::optional<TurnoutPosition> observed, Instant now)
    {
        const bool matchesTarget = observed == target_;
        switch (motionState_)
        {
        case MotionState::Moving:
        case MotionState::Reacquiring:
        {
            const bool timedOut = movementDeadline_.expired(now);
            // A first arrival can start settling at the deadline. After
            // feedback drops out, reacquisition must fit the original timeout.
            if (matchesTarget && (motionState_ == MotionState::Moving || !timedOut))
            {
                motionState_ = MotionState::Settling;
                settleDeadline_.arm(now, settleDuration_);
            }
            else if (timedOut)
            {
                movementDeadline_.disarm();
                motionState_ = MotionState::Faulted;
            }
            break;
        }

        case MotionState::Settling:
            if (!matchesTarget)
            {
                settleDeadline_.disarm();
                if (movementDeadline_.armed() && !movementDeadline_.expired(now))
                {
                    motionState_ = MotionState::Reacquiring;
                }
                else
                {
                    movementDeadline_.disarm();
                    motionState_ = MotionState::Faulted;
                }
            }
            else if (settleDeadline_.expired(now))
            {
                motionState_ = MotionState::AtRest;
                movementDeadline_.disarm();
                settleDeadline_.disarm();
            }
            break;

        case MotionState::AtRest:
            if (observed.has_value() && *observed != target_)
            {
                motionState_ = MotionState::Faulted;
            }
            break;

        case MotionState::Faulted:
            if (matchesTarget)
            {
                motionState_ = MotionState::Settling;
                settleDeadline_.arm(now, settleDuration_);
            }
            break;
        }
    }

    TurnoutState state() const
    {
        switch (motionState_)
        {
        case MotionState::AtRest:
            return (target_ == TurnoutPosition::closed()) ? TurnoutState::Closed : TurnoutState::Thrown;
        case MotionState::Moving:
        case MotionState::Reacquiring:
        case MotionState::Settling:
            return TurnoutState::Moving;
        case MotionState::Faulted:
            return TurnoutState::Unknown;
        }

        return TurnoutState::Unknown;
    }

private:
    enum class MotionState
    {
        AtRest,
        Moving,
        Reacquiring,
        Settling,
        Faulted
    };

    TurnoutPosition target_;
    Duration movementTimeout_;
    Duration settleDuration_;
    MotionState motionState_;
    Deadline movementDeadline_;
    Deadline settleDeadline_;
};
