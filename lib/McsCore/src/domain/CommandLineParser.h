#pragma once

#include <cctype>
#include <exception>
#include <optional>
#include <string>
#include <vector>

#include "domain/ParsedCommand.h"
#include "domain/BrokerAddress.h"
#include "domain/TurnoutId.h"
#include "domain/TurnoutConfig.h"
#include "domain/Orientation.h"

class CommandLineParser
{
public:
    static ParsedCommand parse(const std::string& line)
    {
        const auto words = tokenize(line);
        if (!words)
        {
            return ParsedCommand::invalid("malformed quoted argument");
        }
        const auto& tokens = *words;

        if (tokens.empty())
        {
            return ParsedCommand::invalid("empty command");
        }

        const std::string& keyword = tokens[0];

        if (keyword == "id" && tokens.size() == 2)
        {
            return parseSetId(tokens);
        }
        if (keyword == "wifi" && tokens.size() == 3)
        {
            return ParsedCommand::setWifi(tokens[1], tokens[2]);
        }
        if (keyword == "broker" && tokens.size() == 3)
        {
            return parseBroker(tokens[1], tokens[2]);
        }
        if (keyword == "turnout" && (tokens.size() == 6 || tokens.size() == 12))
        {
            return parseSetTurnout(tokens);
        }
        if (keyword == "address" && tokens.size() == 3)
        {
            return parseSetLocoNetAddress(tokens);
        }
        if (keyword == "show" && tokens.size() == 1)
        {
            return ParsedCommand::show();
        }
        if (keyword == "save" && tokens.size() == 1)
        {
            return ParsedCommand::save();
        }
        if (keyword == "reboot" && tokens.size() == 1)
        {
            return ParsedCommand::reboot();
        }

        return ParsedCommand::invalid("unrecognized command or arguments");
    }

    static ParsedCommand parseBroker(const std::string& host, const std::string& portText)
    {
        int port;
        if (!parseInt(portText, port))
        {
            return ParsedCommand::invalid("broker: expected an integer port");
        }
        if (!BrokerAddress::validPort(port))
        {
            return ParsedCommand::invalid("broker: port must be 1-65535");
        }
        if (!BrokerAddress::validFallbackHost(host))
        {
            return ParsedCommand::invalid("broker: expected a complete IPv4 address or hostname");
        }
        return ParsedCommand::setBroker(host, port);
    }

private:
    static std::optional<std::vector<std::string>> tokenize(const std::string& line)
    {
        std::vector<std::string> tokens;
        size_t i = 0;
        size_t n = line.size();

        while (i < n)
        {
            while (i < n && std::isspace(static_cast<unsigned char>(line[i])))
            {
                ++i;
            }
            if (i >= n)
            {
                break;
            }

            if (line[i] == '"')
            {
                ++i;
                size_t start = i;
                while (i < n && line[i] != '"')
                {
                    ++i;
                }
                if (i == n || (i + 1 < n && !std::isspace(static_cast<unsigned char>(line[i + 1]))))
                {
                    return std::nullopt;
                }
                tokens.push_back(line.substr(start, i - start));
                ++i;
            }
            else
            {
                size_t start = i;
                while (i < n && !std::isspace(static_cast<unsigned char>(line[i])))
                {
                    ++i;
                }
                tokens.push_back(line.substr(start, i - start));
            }
        }

        return tokens;
    }

    static bool parseInt(const std::string& text, int& value)
    {
        try
        {
            size_t consumed = 0;
            value = std::stoi(text, &consumed);
            return consumed == text.size();
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    static ParsedCommand parseSetId(const std::vector<std::string>& tokens)
    {
        int value;
        if (!parseInt(tokens[1], value))
        {
            return ParsedCommand::invalid("id: expected an integer");
        }
        return ParsedCommand::setId(value);
    }

    static ParsedCommand parseSetLocoNetAddress(const std::vector<std::string>& tokens)
    {
        // address <n> <locoNetAddress>
        int n;
        int address;
        if (!parseInt(tokens[1], n) || !parseInt(tokens[2], address))
        {
            return ParsedCommand::invalid("address: expected integers for n/address");
        }
        if (n < 1 || n > 8)
        {
            return ParsedCommand::invalid("address: n must be 1-8");
        }
        return ParsedCommand::setLocoNetAddress(n - 1, address);
    }

    static ParsedCommand parseSetTurnout(const std::vector<std::string>& tokens)
    {
        const bool legacy = tokens.size() == 12;
        const size_t orientationIndex = legacy ? 6 : 4;
        if (tokens[2] != "pin" || tokens[orientationIndex] != "orientation")
        {
            return ParsedCommand::invalid("turnout: malformed command");
        }

        // Older serial scripts still send feedback and timing arguments.
        if (legacy)
        {
            if (tokens[4] != "fb" || tokens[8] != "settle" || tokens[10] != "timeout")
            {
                return ParsedCommand::invalid("turnout: malformed command");
            }
            int ignored;
            if (!parseInt(tokens[5], ignored) || !parseInt(tokens[9], ignored) || !parseInt(tokens[11], ignored))
            {
                return ParsedCommand::invalid("turnout: expected integers for fb/settle/timeout");
            }
        }

        int n;
        int outputPin;
        if (!parseInt(tokens[1], n) || !parseInt(tokens[3], outputPin))
        {
            return ParsedCommand::invalid("turnout: expected integers for n/pin");
        }

        if (n < 1 || n > 8)
        {
            return ParsedCommand::invalid("turnout: n must be 1-8");
        }
        Orientation orientation = Orientation::normal();
        const std::string& orientationName = tokens[orientationIndex + 1];
        if (orientationName == "inverted")
        {
            orientation = Orientation::inverted();
        }
        else if (orientationName != "normal")
        {
            return ParsedCommand::invalid("turnout: orientation must be normal or inverted");
        }

        TurnoutConfig config(TurnoutId(n), outputPin, orientation);
        return ParsedCommand::setTurnout(n - 1, config);
    }
};
