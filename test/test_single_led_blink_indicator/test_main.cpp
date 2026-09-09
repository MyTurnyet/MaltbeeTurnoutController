#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/SingleLedBlinkIndicator.h"
#include "support/FakeDigitalOutput.h"
#include "support/FakeClock.h"

TEST_CASE("SingleLedBlinkIndicator blinks High at the start of WirelessSetup")
{
    FakeDigitalOutput led;
    FakeClock clock;
    SingleLedBlinkIndicator indicator(led, clock, Duration(100));

    indicator.show(BootMode::WirelessSetup);
    indicator.update();

    REQUIRE(led.level() == Level::High);
}

TEST_CASE("SingleLedBlinkIndicator blinks Low after the half period in WirelessSetup")
{
    FakeDigitalOutput led;
    FakeClock clock;
    SingleLedBlinkIndicator indicator(led, clock, Duration(100));

    indicator.show(BootMode::WirelessSetup);
    clock.advanceBy(Duration(100));
    indicator.update();

    REQUIRE(led.level() == Level::Low);
}

TEST_CASE("SingleLedBlinkIndicator leaves the LED Low in Normal")
{
    FakeDigitalOutput led;
    FakeClock clock;
    SingleLedBlinkIndicator indicator(led, clock, Duration(100));

    indicator.show(BootMode::Normal);
    indicator.update();

    REQUIRE(led.level() == Level::Low);
    REQUIRE(led.writeCallCount() == 1);
}

TEST_CASE("SingleLedBlinkIndicator turns the LED off when leaving WirelessSetup")
{
    FakeDigitalOutput led;
    FakeClock clock;
    SingleLedBlinkIndicator indicator(led, clock, Duration(100));

    indicator.show(BootMode::WirelessSetup);
    indicator.update();
    indicator.show(BootMode::Normal);
    indicator.update();

    REQUIRE(led.level() == Level::Low);
}

TEST_CASE("SingleLedBlinkIndicator leaves the LED Low in NeedsCommissioning")
{
    FakeDigitalOutput led;
    FakeClock clock;
    SingleLedBlinkIndicator indicator(led, clock, Duration(100));

    indicator.show(BootMode::NeedsCommissioning);
    indicator.update();

    REQUIRE(led.level() == Level::Low);
}
