#include <catch2/catch_test_macros.hpp>

#include "adapters/DirectionRecoveryCommands.h"

namespace
{
class Recovery : public DirectionRecovery
{
public:
    std::string status() override { return "waiting"; }
    std::string reset() override { return "reset"; }
    std::string stage(int channel, TurnoutPosition direction) override
    {
        return std::to_string(channel) + (direction == TurnoutPosition::closed() ? " closed" : " thrown");
    }
};
}

TEST_CASE("Direction recovery commands accept status, reset and explicit directions")
{
    Recovery recovery;
    REQUIRE(DirectionRecoveryCommands::handle(recovery, "recovery") == "waiting");
    REQUIRE(DirectionRecoveryCommands::handle(recovery, "recovery reset") == "reset");
    REQUIRE(DirectionRecoveryCommands::handle(recovery, "recovery 8 thrown") == "8 thrown");
    REQUIRE(DirectionRecoveryCommands::handle(recovery, "recovery 1 closed") == "1 closed");
}

TEST_CASE("Direction recovery commands reject invalid inputs without echoing data")
{
    Recovery recovery;
    REQUIRE_FALSE(DirectionRecoveryCommands::handle(recovery, "wifi test test-marker"));
    for (const auto* invalid : {"recovery 0 closed", "recovery 9 thrown", "recovery 1 test-marker",
                               "recovery reset test-marker", "recovery 1 closed test-marker"})
    {
        auto result = DirectionRecoveryCommands::handle(recovery, invalid);
        REQUIRE(result);
        REQUIRE(result->find("ERROR:") == 0);
        REQUIRE(result->find("test-marker") == std::string::npos);
    }
}
