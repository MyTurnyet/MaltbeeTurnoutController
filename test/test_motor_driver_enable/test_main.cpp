#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "domain/MotorDriverEnable.h"
#include "support/FakeDigitalOutput.h"

TEST_CASE("MotorDriverEnable does not touch the output when constructed")
{
    FakeDigitalOutput standby;

    MotorDriverEnable enable(standby);

    REQUIRE(standby.writeCallCount() == 0);
    REQUIRE(standby.level() == Level::Low);
}

TEST_CASE("enable() drives the standby output High")
{
    FakeDigitalOutput standby;
    MotorDriverEnable enable(standby);

    enable.enable();

    REQUIRE(standby.level() == Level::High);
    REQUIRE(standby.writeCallCount() == 1);
}

TEST_CASE("disable() drives the standby output Low")
{
    FakeDigitalOutput standby;
    MotorDriverEnable enable(standby);
    enable.enable();

    enable.disable();

    REQUIRE(standby.level() == Level::Low);
    REQUIRE(standby.writeCallCount() == 2);
}

TEST_CASE("disable() drives the output Low even when never enabled")
{
    FakeDigitalOutput standby;
    MotorDriverEnable enable(standby);

    enable.disable();

    REQUIRE(standby.level() == Level::Low);
    REQUIRE(standby.writeCallCount() == 1);
}
