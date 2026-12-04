#pragma once

#include <array>
#include <optional>
#include <utility>

#include "domain/MotorDriverEnable.h"
#include "domain/Turnout.h"
#include "domain/TurnoutId.h"
#include "domain/TurnoutPosition.h"
#include "ports/DirectionStore.h"
#include "ports/PositionBroadcaster.h"
#include "ports/TurnoutCommandSink.h"

class TurnoutRegistry : public TurnoutCommandSink, public PositionBroadcaster
{
public:
    static constexpr int TurnoutsPerNode = DirectionSnapshot::kChannelCount;
    using ChannelMask = DirectionSnapshot::Mask;

    enum class RecoveryStatus
    {
        Enabled,
        NoWiredChannels,
        Missing,
        Corrupt,
        ReadError,
        Mismatched,
        Incomplete,
        WriteFailed,
        Indeterminate
    };

    struct TickResult
    {
        ChannelMask appliedChannels = 0;
        ChannelMask changedChannels = 0;
        DirectionWriteResult persistence = DirectionWriteResult::NotNeeded;
    };

    TurnoutRegistry(int nodeId, std::array<Turnout, TurnoutsPerNode> turnouts)
        : nodeId_(nodeId), turnouts_(std::move(turnouts))
    {
    }

    TurnoutRegistry(const NodeConfig& config, std::array<Turnout, TurnoutsPerNode> turnouts,
        DirectionStore& store, MotorDriverEnable& bridge)
        : nodeId_(config.id().value()), turnouts_(std::move(turnouts)),
          guard_(Guard{store, bridge, DirectionSnapshot(config)})
    {
    }

    void begin()
    {
        if (guard_)
        {
            restoreDirections();
            return;
        }
        for (auto& turnout : turnouts_)
        {
            turnout.begin();
        }
    }

    void command(TurnoutId id, TurnoutPosition position) override
    {
        const int owningNode = id.node();
        const int channel = id.channel();

        if (owningNode != nodeId_)
        {
            return;
        }

        if (channel < 1 || channel > TurnoutsPerNode)
        {
            return;
        }

        const auto index = static_cast<std::size_t>(channel - 1);
        if (!guard_ || enabled())
        {
            if (!guard_ || (guard_->directions.wiredChannels() & DirectionSnapshot::channelBit(index)))
            {
                pending_[index] = position;
            }
        }
        else if (guard_->directions.addressedChannels() & DirectionSnapshot::channelBit(index))
        {
            stageDirection(index, position);
        }
    }

    TickResult tick(bool blocked = false)
    {
        if (blocked)
        {
            pending_ = {};
            discardRemoteRecoveryDirections();
            return {};
        }
        if (!guard_)
        {
            return applyPending();
        }
        if (!enabled())
        {
            return tryEnable();
        }

        auto next = guard_->directions;
        for (std::size_t i = 0; i < pending_.size(); ++i)
        {
            if (pending_[i])
            {
                next.setPosition(i, *pending_[i]);
            }
        }
        if (next == guard_->directions)
        {
            return applyPending();
        }
        const auto result = saveWithReadBack(next);
        if (result != DirectionWriteResult::Committed)
        {
            pending_ = {};
            return {0, 0, result};
        }
        guard_->directions = next;
        auto applied = applyPending();
        applied.persistence = result;
        return applied;
    }

    void reportAll() override
    {
        if (!enabled())
        {
            return;
        }
        for (std::size_t i = 0; i < turnouts_.size(); ++i)
        {
            if (!guard_ || (guard_->directions.wiredChannels() & DirectionSnapshot::channelBit(i)))
            {
                turnouts_[i].reportCurrent();
            }
        }
    }

    bool enabled() const
    {
        return !guard_ || guard_->status == RecoveryStatus::Enabled;
    }

    RecoveryStatus recoveryStatus() const
    {
        return guard_ ? guard_->status : RecoveryStatus::Enabled;
    }

    ChannelMask awaitingDirections() const
    {
        if (!guard_ || enabled())
        {
            return 0;
        }
        return guard_->directions.wiredChannels() & ~guard_->directions.knownChannels();
    }

    std::optional<TurnoutPosition> appliedDirection(int channel) const
    {
        if (!guard_ || !enabled() || channel < 1 || channel > TurnoutsPerNode)
        {
            return std::nullopt;
        }
        return guard_->directions.position(static_cast<std::size_t>(channel - 1));
    }

    bool stageLocalDirection(int channel, TurnoutPosition position)
    {
        if (!guard_ || enabled() || channel < 1 || channel > TurnoutsPerNode)
        {
            return false;
        }
        const auto index = static_cast<std::size_t>(channel - 1);
        const auto bit = DirectionSnapshot::channelBit(index);
        if (!(guard_->directions.wiredChannels() & bit) || (guard_->directions.addressedChannels() & bit))
        {
            return false;
        }
        stageDirection(index, position);
        return true;
    }

    void discardRemoteRecoveryDirections()
    {
        if (guard_ && !enabled())
        {
            guard_->directions.forgetDirections(guard_->directions.addressedChannels());
        }
    }

    DirectionWriteResult resetDirections()
    {
        if (!guard_)
        {
            return DirectionWriteResult::Unchanged;
        }
        auto next = guard_->directions;
        next.forgetDirections(next.knownChannels());
        const auto result = saveWithReadBack(next);
        if (result == DirectionWriteResult::Committed)
        {
            guard_->bridge.disable();
            setRecoveryStatus(RecoveryStatus::Incomplete);
        }
        return result;
    }

private:
    struct Guard
    {
        DirectionStore& store;
        MotorDriverEnable& bridge;
        DirectionSnapshot directions;
        RecoveryStatus status = RecoveryStatus::Incomplete;
        bool receivedDirection = false;
    };

    void restoreDirections()
    {
        guard_->bridge.disable();
        setRecoveryStatus(RecoveryStatus::Incomplete);
        if (guard_->directions.wiredChannels() == 0)
        {
            guard_->status = RecoveryStatus::NoWiredChannels;
            return;
        }
        const auto stored = guard_->store.load();
        switch (stored.status)
        {
            case DirectionLoadStatus::Missing: guard_->status = RecoveryStatus::Missing; return;
            case DirectionLoadStatus::Corrupt: guard_->status = RecoveryStatus::Corrupt; return;
            case DirectionLoadStatus::ReadError: guard_->status = RecoveryStatus::ReadError; return;
            case DirectionLoadStatus::Loaded: break;
        }
        if (!stored.snapshot || !stored.snapshot->matchesMapping(guard_->directions))
        {
            guard_->status = RecoveryStatus::Mismatched;
            return;
        }
        guard_->directions = *stored.snapshot;
        if (stored.snapshot->complete())
        {
            enableBridges();
        }
        else
        {
            discardRemoteRecoveryDirections();
        }
    }

    void enableBridges()
    {
        for (std::size_t i = 0; i < turnouts_.size(); ++i)
        {
            if (const auto position = guard_->directions.position(i))
            {
                turnouts_[i].begin(*position);
            }
        }
        guard_->bridge.enable();
        guard_->status = RecoveryStatus::Enabled;
    }

    void stageDirection(std::size_t index, TurnoutPosition position)
    {
        guard_->directions.setPosition(index, position);
        guard_->receivedDirection = true;
    }

    TickResult tryEnable()
    {
        if (!guard_->receivedDirection || !guard_->directions.complete())
        {
            return {};
        }
        // Retry only after another direction arrives. Failed storage must not
        // turn a quiet recovery loop into a stream of flash writes.
        guard_->receivedDirection = false;
        const auto result = saveWithReadBack(guard_->directions);
        if (result != DirectionWriteResult::Committed)
        {
            if (result == DirectionWriteResult::Unchanged)
            {
                guard_->status = RecoveryStatus::WriteFailed;
            }
            return {0, 0, result};
        }
        enableBridges();
        return {guard_->directions.wiredChannels(), 0, result};
    }

    DirectionWriteResult saveWithReadBack(const DirectionSnapshot& next)
    {
        const auto result = guard_->store.save(next);
        if (result == DirectionWriteResult::Committed)
        {
            return result;
        }
        if (result == DirectionWriteResult::Unchanged)
        {
            if (!enabled())
            {
                return result;
            }
            const auto stored = guard_->store.load();
            if (stored.status == DirectionLoadStatus::Loaded && stored.snapshot && *stored.snapshot == guard_->directions)
            {
                return result;
            }
        }
        guard_->bridge.disable();
        setRecoveryStatus(RecoveryStatus::Indeterminate);
        return DirectionWriteResult::Indeterminate;
    }

    void setRecoveryStatus(RecoveryStatus status)
    {
        pending_ = {};
        guard_->receivedDirection = false;
        guard_->directions.forgetDirections(guard_->directions.knownChannels());
        guard_->status = status;
    }

    TickResult applyPending()
    {
        TickResult result;
        for (std::size_t i = 0; i < pending_.size(); ++i)
        {
            if (pending_[i])
            {
                const auto bit = DirectionSnapshot::channelBit(i);
                result.appliedChannels |= bit;
                if (turnouts_[i].moveTo(*pending_[i]))
                {
                    result.changedChannels |= bit;
                }
                pending_[i].reset();
            }
        }
        return result;
    }

    int nodeId_;
    std::array<Turnout, TurnoutsPerNode> turnouts_;
    std::array<std::optional<TurnoutPosition>, TurnoutsPerNode> pending_;
    std::optional<Guard> guard_;
};
