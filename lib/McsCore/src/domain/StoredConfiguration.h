#pragma once

#include <optional>

#include "domain/NodeConfig.h"

enum class ConfigurationState
{
    Current,
    Older,
    Missing,
    Corrupt,
    ReadError
};

struct StoredConfiguration
{
    ConfigurationState state;
    std::optional<NodeConfig> active;
    std::optional<NodeConfig> olderDraft;

    NodeConfig commissioningDraft() const
    {
        if (active)
        {
            return *active;
        }
        return olderDraft.value_or(NodeConfig::factoryDefault());
    }
};
