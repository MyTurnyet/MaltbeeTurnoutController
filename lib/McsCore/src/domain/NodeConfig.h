#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "domain/NodeId.h"
#include "domain/WifiCredentials.h"
#include "domain/BrokerAddress.h"
#include "domain/TurnoutConfig.h"
#include "domain/TurnoutId.h"
#include "domain/TurnoutPins.h"
#include "domain/Orientation.h"

struct ConfigError
{
    std::string message;

    bool operator==(const ConfigError& other) const
    {
        return message == other.message;
    }

    bool operator!=(const ConfigError& other) const
    {
        return !(*this == other);
    }
};

class NodeConfig
{
public:
    static constexpr int kMinLocoNetAddress = 1;
    static constexpr int kMaxLocoNetAddress = 2048;

    NodeConfig(NodeId id, WifiCredentials wifi, BrokerAddress broker, std::array<TurnoutConfig, 8> turnouts,
               std::array<int, 8> locoNetAddresses = {})
        : id_(id),
          wifi_(std::move(wifi)),
          broker_(std::move(broker)),
          turnouts_(std::move(turnouts)),
          locoNetAddresses_(locoNetAddresses)
    {
    }

    static NodeConfig factoryDefault()
    {
        Orientation orientation = Orientation::normal();

        std::array<TurnoutConfig, 8> turnouts{
            TurnoutConfig(TurnoutId(1), TurnoutPins::kUnwired, orientation),
            TurnoutConfig(TurnoutId(2), TurnoutPins::kUnwired, orientation),
            TurnoutConfig(TurnoutId(3), TurnoutPins::kUnwired, orientation),
            TurnoutConfig(TurnoutId(4), TurnoutPins::kUnwired, orientation),
            TurnoutConfig(TurnoutId(5), TurnoutPins::kUnwired, orientation),
            TurnoutConfig(TurnoutId(6), TurnoutPins::kUnwired, orientation),
            TurnoutConfig(TurnoutId(7), TurnoutPins::kUnwired, orientation),
            TurnoutConfig(TurnoutId(8), TurnoutPins::kUnwired, orientation)
        };

        return NodeConfig(NodeId(0), WifiCredentials("", ""), BrokerAddress("", 1883), turnouts);
    }

    NodeId id() const
    {
        return id_;
    }

    const WifiCredentials& wifi() const
    {
        return wifi_;
    }

    const BrokerAddress& broker() const
    {
        return broker_;
    }

    const std::array<TurnoutConfig, 8>& turnouts() const
    {
        return turnouts_;
    }

    NodeConfig withId(NodeId id) const
    {
        return NodeConfig(id, wifi_, broker_, turnouts_, locoNetAddresses_);
    }

    NodeConfig withWifi(WifiCredentials wifi) const
    {
        return NodeConfig(id_, std::move(wifi), broker_, turnouts_, locoNetAddresses_);
    }

    NodeConfig withBroker(BrokerAddress broker) const
    {
        return NodeConfig(id_, wifi_, std::move(broker), turnouts_, locoNetAddresses_);
    }

    NodeConfig withTurnout(int index, TurnoutConfig turnout) const
    {
        std::array<TurnoutConfig, 8> updated = turnouts_;
        updated[index] = turnout;
        return NodeConfig(id_, wifi_, broker_, updated, locoNetAddresses_);
    }

    // LocoNet turnout address for each channel; 0 means unconfigured.
    const std::array<int, 8>& locoNetAddresses() const
    {
        return locoNetAddresses_;
    }

    std::array<int, 8> mqttTurnoutAddresses() const
    {
        auto active = locoNetAddresses_;
        for (std::size_t channel = 0; channel < active.size(); ++channel)
        {
            if (!hasDirectionPin(channel) || active[channel] < kMinLocoNetAddress || active[channel] > kMaxLocoNetAddress)
            {
                active[channel] = 0;
            }
        }
        return active;
    }

    std::string mqttTurnoutWarning(std::size_t channel) const
    {
        const bool addressed = locoNetAddresses_[channel] != 0;
        const bool wired = hasDirectionPin(channel);
        if (addressed == wired)
        {
            return {};
        }
        const auto label = "Turnout " + std::to_string(channel + 1);
        return label + (addressed ? " has a LocoNet address but no direction GPIO"
                                  : " is wired but has no LocoNet address") + "; MQTT is inactive.";
    }

    NodeConfig withLocoNetAddress(int index, int address) const
    {
        std::array<int, 8> updated = locoNetAddresses_;
        updated[index] = address;
        return NodeConfig(id_, wifi_, broker_, turnouts_, updated);
    }

    std::vector<ConfigError> validate() const
    {
        std::vector<ConfigError> errors;

        if (id_.value() < 1 || id_.value() > 16)
        {
            errors.push_back(ConfigError{"Node id out of range (must be 1-16)"});
        }
        if (!BrokerAddress::validPort(broker_.port()))
        {
            errors.push_back(ConfigError{"Broker port out of range (must be 1-65535)"});
        }

        std::vector<int> seenPins;
        for (const auto& turnout : turnouts_)
        {
            appendPinErrors(turnout, seenPins, errors);
        }

        appendLocoNetAddressErrors(errors);
        return errors;
    }

    bool operator==(const NodeConfig& other) const
    {
        return id_ == other.id_ && wifi_ == other.wifi_ && broker_ == other.broker_ && turnouts_ == other.turnouts_
            && locoNetAddresses_ == other.locoNetAddresses_;
    }

    bool operator!=(const NodeConfig& other) const
    {
        return !(*this == other);
    }

private:
    bool hasDirectionPin(std::size_t channel) const
    {
        const auto& allowed = TurnoutPins::kOutput;
        return std::find(allowed.begin(), allowed.end(), turnouts_[channel].outputPin()) != allowed.end();
    }

    static void appendPinErrors(const TurnoutConfig& turnout, std::vector<int>& seenPins,
        std::vector<ConfigError>& errors)
    {
        const int pin = turnout.outputPin();
        const auto& allowed = TurnoutPins::kOutput;
        if (pin == TurnoutPins::kUnwired)
        {
            return;
        }
        if (std::find(allowed.begin(), allowed.end(), pin) == allowed.end())
        {
            errors.push_back(ConfigError{"Turnout " + std::to_string(turnout.id().value())
                + " output pin " + std::to_string(pin) + " is unavailable"});
            return;
        }
        if (std::find(seenPins.begin(), seenPins.end(), pin) != seenPins.end())
        {
            errors.push_back(ConfigError{"Pin " + std::to_string(pin) + " used by more than one turnout"});
        }
        seenPins.push_back(pin);
    }

    void appendLocoNetAddressErrors(std::vector<ConfigError>& errors) const
    {
        for (int index = 0; index < 8; ++index)
        {
            appendLocoNetAddressErrorsFor(index, errors);
        }
    }

    void appendLocoNetAddressErrorsFor(int index, std::vector<ConfigError>& errors) const
    {
        const int address = locoNetAddresses_[index];
        if (address == 0)
        {
            return;
        }
        if (address < kMinLocoNetAddress || address > kMaxLocoNetAddress)
        {
            errors.push_back(ConfigError{"Turnout " + std::to_string(index + 1) +
                                         " LocoNet address out of range (must be 0 or 1-2048)"});
            return;
        }
        appendDuplicateLocoNetAddressErrors(index, errors);
    }

    void appendDuplicateLocoNetAddressErrors(int index, std::vector<ConfigError>& errors) const
    {
        for (int other = index + 1; other < 8; ++other)
        {
            if (locoNetAddresses_[other] == locoNetAddresses_[index])
            {
                errors.push_back(ConfigError{"LocoNet address " + std::to_string(locoNetAddresses_[index]) +
                                             " used by turnouts " + std::to_string(index + 1) + " and " +
                                             std::to_string(other + 1)});
            }
        }
    }

    NodeId id_;
    WifiCredentials wifi_;
    BrokerAddress broker_;
    std::array<TurnoutConfig, 8> turnouts_;
    std::array<int, 8> locoNetAddresses_;
};
