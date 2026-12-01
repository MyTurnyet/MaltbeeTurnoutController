#pragma once

#include <optional>

#include "ports/ConfigStore.h"
#include "domain/NodeConfig.h"

class FakeConfigStore : public ConfigStore
{
public:
    bool save(const NodeConfig& config) override
    {
        if (writeFails)
        {
            return false;
        }
        saved_ = config;
        return true;
    }

    std::optional<NodeConfig> load() override
    {
        if (readFails)
        {
            return std::nullopt;
        }
        if (saved_.has_value())
        {
            return saved_;
        }

        return NodeConfig::factoryDefault();
    }

    const std::optional<NodeConfig>& saved() const
    {
        return saved_;
    }

    bool readFails = false;
    bool writeFails = false;

private:
    std::optional<NodeConfig> saved_;
};
