#pragma once

#include <optional>
#include <string>
#include <vector>

#include "domain/WebFormSubmission.h"
#include "domain/CommissioningSession.h"
#include "domain/CommandLineParser.h"
#include "domain/ParsedCommand.h"
#include "domain/NodeConfig.h"
#include "domain/TurnoutPins.h"

class WebFormCommissioningAdapter
{
public:
    explicit WebFormCommissioningAdapter(CommissioningSession& session) : session_(session)
    {
    }

    std::string submit(const WebFormSubmission& form)
    {
        if (form.clearWifiPassword && !form.wifiPassword.empty())
        {
            return "ERROR: Leave the WiFi password field blank to clear the saved password";
        }

        CommissioningSession staged = session_;
        const auto host = brokerInput(form);
        if (!host)
        {
            return "ERROR: Enter a complete broker IPv4 address or a hostname, using only one field.";
        }
        const auto broker = staged.apply(CommandLineParser::parseBroker(*host, form.brokerPort));
        if (isError(broker.response))
        {
            return broker.response;
        }

        for (const std::string& line : buildCommandLines(form))
        {
            CommissioningResult result = staged.apply(CommandLineParser::parse(line));
            if (isError(result.response))
            {
                return result.response;
            }
        }

        std::string password = form.wifiPassword;
        if (password.empty() && !form.clearWifiPassword)
        {
            const auto savedPassword = session_.savedWifiPassword();
            if (!savedPassword)
            {
                return "ERROR: could not read the saved WiFi password. Enter a password or explicitly clear it.";
            }
            password = *savedPassword;
        }
        staged.apply(ParsedCommand::setWifi(form.wifiSsid, password));

        CommissioningResult saveResult = session_.saveDraft(staged.draft());
        if (isError(saveResult.response))
        {
            return saveResult.response;
        }

        CommissioningResult rebootResult = session_.apply(ParsedCommand::reboot());
        if (rebootResult.rebootRequested)
        {
            rebootRequested_ = true;
        }
        return rebootResult.response;
    }

    bool rebootRequested() const
    {
        return rebootRequested_;
    }

    WebFormSubmission currentValues() const
    {
        const NodeConfig& config = session_.draft();

        WebFormSubmission form;
        form.nodeId = config.id().value() == 0 ? "" : std::to_string(config.id().value());
        form.wifiSsid = config.wifi().ssid();
        const auto& host = config.broker().host();
        form.brokerHost = host == "..." ? "" : host;
        form.brokerPort = std::to_string(config.broker().port());

        for (size_t i = 0; i < form.turnouts.size(); ++i)
        {
            const TurnoutConfig& turnout = config.turnouts()[i];
            form.turnouts[i].mqttWarning = config.mqttTurnoutWarning(i);
            if (config.locoNetAddresses()[i] != 0)
            {
                form.turnouts[i].locoNetAddress = std::to_string(config.locoNetAddresses()[i]);
            }
            if (form.nodeId.empty() && turnout.outputPin() == TurnoutPins::kUnwired)
            {
                continue;
            }

            form.turnouts[i].pin = std::to_string(turnout.outputPin());
            form.turnouts[i].orientation = turnout.orientation().isInverted() ? "inverted" : "normal";
        }

        return form;
    }

private:
    static std::optional<std::string> brokerInput(const WebFormSubmission& form)
    {
        const auto& octets = form.brokerHostOctets;
        if (octets == std::array<std::string, 4>{})
        {
            return form.brokerHost;
        }
        if (!form.brokerHost.empty())
        {
            return std::nullopt;
        }
        const auto host = octets[0] + "." + octets[1] + "." + octets[2] + "." + octets[3];
        if (BrokerAddress::ipv4Octets(host).front().empty())
        {
            return std::nullopt;
        }
        return host;
    }

    static bool isError(const std::string& response)
    {
        return response.rfind("ERROR", 0) == 0;
    }

    static std::vector<std::string> buildCommandLines(const WebFormSubmission& form)
    {
        std::vector<std::string> lines;
        lines.push_back("id " + form.nodeId);

        for (size_t i = 0; i < form.turnouts.size(); ++i)
        {
            const WebFormTurnoutField& field = form.turnouts[i];
            if (field.pin.empty())
            {
                continue;
            }

            lines.push_back("turnout " + std::to_string(i + 1)
                + " pin " + field.pin
                + " orientation " + field.orientation);
        }

        for (size_t i = 0; i < form.turnouts.size(); ++i)
        {
            const std::string& address = form.turnouts[i].locoNetAddress;
            lines.push_back("address " + std::to_string(i + 1) + " " + (address.empty() ? "0" : address));
        }

        return lines;
    }

    CommissioningSession& session_;
    bool rebootRequested_ = false;
};
