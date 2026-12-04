#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "domain/TurnoutConfig.h"
#include "domain/TurnoutId.h"
#include "domain/Orientation.h"

TEST_CASE("TurnoutConfig reports the fields it was constructed with")
{
    TurnoutConfig config(TurnoutId(1), 13, Orientation::normal());

    REQUIRE(config.id() == TurnoutId(1));
    REQUIRE(config.outputPin() == 13);
    REQUIRE_FALSE(config.orientation().isInverted());
}

TEST_CASE("TurnoutConfigs with equal fields are equal")
{
    TurnoutConfig a(TurnoutId(1), 13, Orientation::normal());
    TurnoutConfig b(TurnoutId(1), 13, Orientation::normal());

    REQUIRE(a == b);
}

TEST_CASE("TurnoutConfigs differing only by id are not equal")
{
    TurnoutConfig a(TurnoutId(1), 13, Orientation::normal());
    TurnoutConfig b(TurnoutId(2), 13, Orientation::normal());

    REQUIRE(a != b);
}

TEST_CASE("TurnoutConfigs differing only by output pin are not equal")
{
    TurnoutConfig a(TurnoutId(1), 13, Orientation::normal());
    TurnoutConfig b(TurnoutId(1), 14, Orientation::normal());

    REQUIRE(a != b);
}

TEST_CASE("TurnoutConfigs differing only by orientation are not equal")
{
    TurnoutConfig a(TurnoutId(1), 13, Orientation::normal());
    TurnoutConfig b(TurnoutId(1), 13, Orientation::inverted());

    REQUIRE(a != b);
}
