#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "domain/Orientation.h"

TEST_CASE("Normal orientation maps Closed to Low and Thrown to High")
{
    Orientation orientation = Orientation::normal();

    REQUIRE(orientation.toLevel(TurnoutPosition::closed()) == Level::Low);
    REQUIRE(orientation.toLevel(TurnoutPosition::thrown()) == Level::High);
}

TEST_CASE("Inverted orientation maps Closed to High and Thrown to Low")
{
    Orientation orientation = Orientation::inverted();

    REQUIRE(orientation.toLevel(TurnoutPosition::closed()) == Level::High);
    REQUIRE(orientation.toLevel(TurnoutPosition::thrown()) == Level::Low);
}

TEST_CASE("isInverted reports whether the orientation is inverted")
{
    REQUIRE_FALSE(Orientation::normal().isInverted());
    REQUIRE(Orientation::inverted().isInverted());
}
