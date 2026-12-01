#pragma once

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
        form.brokerHost = config.broker().host();
        form.brokerPort = std::to_string(config.broker().port());

        for (size_t i = 0; i < form.turnouts.size(); ++i)
        {
            const TurnoutConfig& turnout = config.turnouts()[i];
            if (config.locoNetAddresses()[i] != 0)
            {
                form.turnouts[i].locoNetAddress = std::to_string(config.locoNetAddresses()[i]);
            }
            if (form.nodeId.empty() && turnout.outputPin() == TurnoutPins::kUnwired
                && turnout.feedbackPin() == TurnoutPins::kUnwired)
            {
                continue;
            }

            form.turnouts[i].pin = std::to_string(turnout.outputPin());
            form.turnouts[i].feedbackPin = std::to_string(turnout.feedbackPin());
            form.turnouts[i].orientation = turnout.orientation().isInverted() ? "inverted" : "normal";
            form.turnouts[i].settleMs = std::to_string(turnout.settleDuration().milliseconds());
            form.turnouts[i].timeoutMs = std::to_string(turnout.movementTimeout().milliseconds());
        }

        return form;
    }

private:
    static bool isError(const std::string& response)
    {
        return response.rfind("ERROR", 0) == 0;
    }

    static std::vector<std::string> buildCommandLines(const WebFormSubmission& form)
    {
        std::vector<std::string> lines;
        lines.push_back("id " + form.nodeId);
        lines.push_back("broker " + form.brokerHost + " " + form.brokerPort);

        for (size_t i = 0; i < form.turnouts.size(); ++i)
        {
            const WebFormTurnoutField& field = form.turnouts[i];
            if (field.pin.empty() && field.feedbackPin.empty())
            {
                continue;
            }

            lines.push_back("turnout " + std::to_string(i + 1)
                + " pin " + field.pin
                + " fb " + field.feedbackPin
                + " orientation " + field.orientation
                + " settle " + field.settleMs
                + " timeout " + field.timeoutMs);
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
