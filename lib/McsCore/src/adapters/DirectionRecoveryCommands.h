#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "ports/DirectionRecovery.h"

class DirectionRecoveryCommands
{
public:
    static std::optional<std::string> handle(DirectionRecovery& recovery, const std::string& line)
    {
        std::string_view input(line);
        if (takeWord(input) != "recovery")
        {
            return std::nullopt;
        }

        const auto action = takeWord(input);
        if (action.empty())
        {
            return recovery.status();
        }

        const auto direction = takeWord(input);
        if (action == "reset" && direction.empty())
        {
            return recovery.reset();
        }

        if (action.size() == 1 && action[0] >= '1' && action[0] <= '8'
            && takeWord(input).empty())
        {
            const int channel = action[0] - '0';
            if (direction == "closed")
            {
                return recovery.stage(channel, TurnoutPosition::closed());
            }
            if (direction == "thrown")
            {
                return recovery.stage(channel, TurnoutPosition::thrown());
            }
        }

        return "ERROR: use recovery, recovery reset, or recovery <1-8> closed|thrown";
    }

private:
    static std::string_view takeWord(std::string_view& input)
    {
        constexpr auto whitespace = " \t\r\n\f\v";
        const auto start = input.find_first_not_of(whitespace);
        if (start == std::string_view::npos)
        {
            input = {};
            return {};
        }
        input.remove_prefix(start);
        const auto end = input.find_first_of(whitespace);
        const auto word = input.substr(0, end);
        input.remove_prefix(word.size());
        return word;
    }
};
