#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "domain/ParsedCommand.h"
#include "domain/NodeConfig.h"
#include "domain/NodeId.h"
#include "domain/WifiCredentials.h"
#include "domain/BrokerAddress.h"
#include "domain/TurnoutConfig.h"
#include "ports/ConfigStore.h"

struct CommissioningResult
{
    std::string response;
    bool rebootRequested;
};

class CommissioningSession
{
public:
    explicit CommissioningSession(ConfigStore& store)
        : store_(store), draft_(store.load().value_or(NodeConfig::factoryDefault()))
    {
    }

    CommissioningSession(ConfigStore& store, NodeConfig initialDraft)
        : store_(store), draft_(std::move(initialDraft))
    {
    }

    const NodeConfig& draft() const
    {
        return draft_;
    }

    std::optional<std::string> savedWifiPassword() const
    {
        const auto config = store_.load();
        if (!config)
        {
            return std::nullopt;
        }
        return config->wifi().password();
    }

    CommissioningResult apply(const ParsedCommand& command)
    {
        switch (command.type())
        {
        case CommandType::SetId:
            draft_ = draft_.withId(NodeId(command.nodeId()));
            return {"OK", false};

        case CommandType::SetWifi:
            draft_ = draft_.withWifi(WifiCredentials(command.wifiSsid(), command.wifiPassword()));
            return {"OK", false};

        case CommandType::SetBroker:
            draft_ = draft_.withBroker(BrokerAddress(command.brokerHost(), command.brokerPort()));
            return {"OK", false};

        case CommandType::SetTurnout:
            draft_ = draft_.withTurnout(command.turnoutIndex(), command.turnoutConfig());
            return {"OK", false};

        case CommandType::SetLocoNetAddress:
            draft_ = draft_.withLocoNetAddress(command.turnoutIndex(), command.locoNetAddress());
            return {"OK", false};

        case CommandType::Show:
            return {formatShow(), false};

        case CommandType::Save:
            return saveDraft(draft_);

        case CommandType::Reboot:
            return {"REBOOTING", true};

        case CommandType::Invalid:
            return {"ERROR: " + command.invalidReason(), false};
        }

        return {"ERROR: unhandled command", false};
    }

    CommissioningResult saveDraft(NodeConfig candidate)
    {
        std::vector<ConfigError> errors = candidate.validate();
        if (!errors.empty())
        {
            std::string response = "ERROR: ";
            for (size_t i = 0; i < errors.size(); ++i)
            {
                if (i > 0)
                {
                    response += "; ";
                }
                response += errors[i].message;
            }
            return {response, false};
        }

        if (!store_.save(candidate))
        {
            return {"ERROR: could not save configuration to flash", false};
        }
        draft_ = std::move(candidate);
        return {"OK: saved", false};
    }

private:
    std::string formatShow() const
    {
        std::string text;
        text += "id: " + std::to_string(draft_.id().value()) + "\n";
        text += "wifi: " + draft_.wifi().ssid() + "\n";
        text += "broker: " + draft_.broker().host() + ":" + std::to_string(draft_.broker().port()) + "\n";

        for (int i = 0; i < 8; ++i)
        {
            const TurnoutConfig& turnout = draft_.turnouts()[i];
            text += "turnout " + std::to_string(i + 1) + ": pin=" + std::to_string(turnout.outputPin())
                + " orientation=" + (turnout.orientation().isInverted() ? "inverted" : "normal")
                + "\n";
        }

        for (int i = 0; i < 8; ++i)
        {
            text += formatAddressLine(i);
        }

        return text;
    }

    std::string formatAddressLine(int index) const
    {
        const int address = draft_.locoNetAddresses()[index];
        std::string line = "address " + std::to_string(index + 1) + ": "
            + (address == 0 ? std::string("(unconfigured)") : std::to_string(address)) + "\n";
        const auto warning = draft_.mqttTurnoutWarning(index);
        if (!warning.empty())
        {
            line += "WARNING: " + warning + "\n";
        }
        return line;
    }

    ConfigStore& store_;
    NodeConfig draft_;
};
