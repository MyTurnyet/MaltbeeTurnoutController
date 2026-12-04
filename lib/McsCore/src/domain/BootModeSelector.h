#pragma once

#include "domain/BootMode.h"
#include "domain/NodeConfig.h"
#include "domain/StoredConfiguration.h"

class BootModeSelector
{
public:
    static BootMode select(const StoredConfiguration& stored, bool wirelessSetupRequested)
    {
        if (wirelessSetupRequested)
        {
            return BootMode::WirelessSetup;
        }
        return stored.active ? select(*stored.active, false) : BootMode::NeedsCommissioning;
    }

    static BootMode select(const NodeConfig& config, bool wirelessSetupRequested)
    {
        if (wirelessSetupRequested)
        {
            return BootMode::WirelessSetup;
        }

        return config.validate().empty() ? BootMode::Normal : BootMode::NeedsCommissioning;
    }
};
