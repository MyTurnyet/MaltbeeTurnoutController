#pragma once

#include <optional>

#include "domain/NodeConfig.h"

class ConfigStore
{
public:
    virtual ~ConfigStore() = default;
    virtual bool save(const NodeConfig& config) = 0;
    // A fresh store returns factory defaults. An unreadable store returns no config.
    virtual std::optional<NodeConfig> load() = 0;
};
