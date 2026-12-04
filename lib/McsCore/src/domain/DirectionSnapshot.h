#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "domain/NodeConfig.h"
#include "domain/TurnoutPosition.h"

class DirectionSnapshotRecord;

// Durable commanded directions for one actuation mapping. No network settings
// are stored here. Channel indexes are zero based and masks use bit zero for CH1.
class DirectionSnapshot
{
public:
    static constexpr std::size_t kChannelCount = 8;
    using Mask = uint8_t;

    explicit DirectionSnapshot(const NodeConfig& config) : nodeId_(config.id().value())
    {
        for (std::size_t i = 0; i < kChannelCount; ++i)
        {
            const auto& turnout = config.turnouts()[i];
            if (turnout.outputPin() != TurnoutPins::kUnwired)
            {
                channels_[i] = {turnout.outputPin(), config.locoNetAddresses()[i], turnout.orientation().isInverted()};
            }
        }
    }

    bool matches(const NodeConfig& config) const
    {
        const DirectionSnapshot mapping(config);
        return matchesMapping(mapping);
    }

    bool matchesMapping(const DirectionSnapshot& other) const
    {
        return nodeId_ == other.nodeId_ && channels_ == other.channels_;
    }

    bool operator==(const DirectionSnapshot& other) const
    {
        return matchesMapping(other) && known_ == other.known_ && thrown_ == other.thrown_;
    }

    static constexpr Mask channelBit(std::size_t index)
    {
        return index < kChannelCount ? static_cast<Mask>(1u << index) : Mask{0};
    }

    Mask wiredChannels() const
    {
        Mask wired = 0;
        for (std::size_t i = 0; i < kChannelCount; ++i)
        {
            if (channels_[i].pin != TurnoutPins::kUnwired)
            {
                wired |= channelBit(i);
            }
        }
        return wired;
    }

    Mask addressedChannels() const
    {
        Mask addressed = 0;
        for (std::size_t i = 0; i < kChannelCount; ++i)
        {
            if (channels_[i].address != 0)
            {
                addressed |= channelBit(i);
            }
        }
        return addressed;
    }

    Mask knownChannels() const { return known_; }

    bool complete() const
    {
        return known_ != 0 && known_ == wiredChannels();
    }

    std::optional<TurnoutPosition> position(std::size_t index) const
    {
        const auto bit = channelBit(index);
        if ((known_ & bit) == 0)
        {
            return std::nullopt;
        }
        return (thrown_ & bit) ? TurnoutPosition::thrown() : TurnoutPosition::closed();
    }

    void setPosition(std::size_t index, TurnoutPosition position)
    {
        if (index >= kChannelCount || channels_[index].pin == TurnoutPins::kUnwired)
        {
            return;
        }
        const auto bit = channelBit(index);
        known_ |= bit;
        if (position == TurnoutPosition::thrown())
        {
            thrown_ |= bit;
        }
        else
        {
            thrown_ &= static_cast<Mask>(~bit);
        }
    }

    void forgetDirections(Mask mask)
    {
        known_ &= static_cast<Mask>(~mask);
        thrown_ &= known_;
    }

private:
    friend class DirectionSnapshotRecord;

    struct Channel
    {
        int pin = TurnoutPins::kUnwired;
        int address = 0;
        bool inverted = false;

        bool operator==(const Channel& other) const
        {
            return pin == other.pin && address == other.address && inverted == other.inverted;
        }
    };

    explicit DirectionSnapshot(int nodeId) : nodeId_(nodeId) {}

    int nodeId_;
    std::array<Channel, kChannelCount> channels_{};
    Mask known_ = 0;
    Mask thrown_ = 0;
};
