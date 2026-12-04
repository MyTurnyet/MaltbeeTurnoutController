#pragma once

#include "ports/DirectionStore.h"

inline DirectionWriteResult saveLocalRecoveryDirection(DirectionStore& store, const NodeConfig& config,
    int channel, TurnoutPosition position)
{
    DirectionSnapshot next(config);
    if (channel < 1 || channel > static_cast<int>(DirectionSnapshot::kChannelCount))
    {
        return DirectionWriteResult::Unchanged;
    }

    const auto index = static_cast<std::size_t>(channel - 1);
    const auto bit = DirectionSnapshot::channelBit(index);
    if (!(next.wiredChannels() & bit) || (next.addressedChannels() & bit))
    {
        return DirectionWriteResult::Unchanged;
    }

    const auto existing = store.load();
    if (existing.status == DirectionLoadStatus::ReadError)
    {
        return DirectionWriteResult::Indeterminate;
    }
    if (existing.status == DirectionLoadStatus::Loaded && existing.snapshot
        && existing.snapshot->matchesMapping(next))
    {
        if (existing.snapshot->complete())
        {
            return DirectionWriteResult::Unchanged;
        }
        next = *existing.snapshot;
        next.forgetDirections(next.addressedChannels());
    }

    next.setPosition(index, position);
    return store.save(next);
}

inline DirectionWriteResult resetSavedDirections(DirectionStore& store, const NodeConfig& config)
{
    return store.save(DirectionSnapshot(config));
}
