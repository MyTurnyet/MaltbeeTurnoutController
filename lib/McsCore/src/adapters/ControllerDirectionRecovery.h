#pragma once

#ifdef ARDUINO

#include "adapters/ControllerNode.h"
#include "domain/LocalDirectionRecovery.h"
#include "ports/ConfigStore.h"
#include "ports/DirectionRecovery.h"

class ControllerDirectionRecovery : public DirectionRecovery
{
public:
    ControllerDirectionRecovery(ConfigStore& configStore, DirectionStore& directionStore)
        : configStore_(configStore), directionStore_(directionStore)
    {
    }

    void attach(ControllerNode& node) { node_ = &node; }

    std::string status() override
    {
        if (node_)
        {
            return node_->recoveryStatus();
        }
        const auto config = loadConfig();
        if (!config)
        {
            return "Bridges disabled. Review and save a valid configuration first.";
        }
        const DirectionSnapshot mapping(*config);
        const auto saved = directionStore_.load();
        if (saved.snapshot && saved.snapshot->matchesMapping(mapping) && saved.snapshot->complete()
            && mapping.wiredChannels() != 0)
        {
            return "Bridges disabled in setup. Saved directions are complete for this wiring.";
        }
        if (mapping.wiredChannels() == 0)
        {
            return "Bridges disabled. No wired turnouts.";
        }

        std::string result = "Bridges disabled. Wired channel directions:";
        for (std::size_t i = 0; i < config->turnouts().size(); ++i)
        {
            const auto bit = DirectionSnapshot::channelBit(i);
            if (mapping.wiredChannels() & bit)
            {
                result += " " + std::to_string(i + 1);
                const bool addressed = (mapping.addressedChannels() & bit) != 0;
                const bool staged = saved.snapshot && saved.snapshot->matchesMapping(mapping)
                    && (saved.snapshot->knownChannels() & bit) != 0;
                result += addressed ? " (MQTT)" : staged ? " (staged)" : " (enter locally)";
            }
        }
        return result;
    }

    std::string stage(int channel, TurnoutPosition direction) override
    {
        const auto config = loadConfig();
        if (!config)
        {
            return "ERROR: save a valid configuration first";
        }
        if (node_)
        {
            if (!node_->matchesMapping(*config))
            {
                return "ERROR: restart to load the saved wiring before staging a direction";
            }
            return node_->stageLocalDirection(channel, direction)
                ? "OK: staged direction. " + node_->recoveryStatus()
                : "ERROR: select a wired channel without a LocoNet address while recovering";
        }
        return describe(saveLocalRecoveryDirection(directionStore_, *config, channel, direction),
            "OK: saved local direction. Restart after staging your directions.",
            "ERROR: select a wired channel without a LocoNet address; use Reset for a complete record");
    }

    std::string reset() override
    {
        const auto config = loadConfig();
        if (!config)
        {
            return "ERROR: save a valid configuration first";
        }
        if (node_ && !node_->matchesMapping(*config))
        {
            return "ERROR: restart to load the saved wiring before resetting directions";
        }
        const auto result = node_ ? node_->resetDirections() : resetSavedDirections(directionStore_, *config);
        return describe(result, "OK: directions reset. Bridges stay disabled until directions are known.",
            "ERROR: could not reset saved directions");
    }

private:
    std::optional<NodeConfig> loadConfig()
    {
        const auto config = configStore_.load();
        return config && config->validate().empty() ? config : std::nullopt;
    }

    static std::string describe(DirectionWriteResult result, const char* success, const char* rejected)
    {
        if (result == DirectionWriteResult::Committed)
        {
            return success;
        }
        if (result == DirectionWriteResult::Indeterminate)
        {
            return "ERROR: direction storage could not be verified; check recovery status before retrying";
        }
        return rejected;
    }

    ConfigStore& configStore_;
    DirectionStore& directionStore_;
    ControllerNode* node_ = nullptr;
};

#endif
