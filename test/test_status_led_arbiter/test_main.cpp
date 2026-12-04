#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <cstdint>

#include "domain/StatusLedArbiter.h"

TEST_CASE("Identify shows whole groups for every supported node ID")
{
    for (int id = 1; id <= 16; ++id)
    {
        CAPTURE(id);
        StatusLedArbiter led{NodeId(id)};
        int pulses = 0;
        int pulsesInFirstGroup = 0;
        const uint32_t cycleMs = static_cast<uint32_t>(id) * 400 + 1000;
        Level lastLevel = Level::Low;
        for (uint32_t time = 0; time <= 9000; time += 20)
        {
            auto level = led.update(Instant(time), false, time == 0, false);
            if (lastLevel == Level::Low && level == Level::High)
            {
                ++pulses;
                if (time < cycleMs)
                {
                    ++pulsesInFirstGroup;
                }
            }
            lastLevel = level;
        }

        REQUIRE(pulsesInFirstGroup == id);
        REQUIRE(pulses % id == 0);
        REQUIRE(lastLevel == Level::Low);
    }
}

TEST_CASE("Collision and identify take priority over an applied-direction flash")
{
    StatusLedArbiter led{NodeId(1)};
    REQUIRE(led.update(Instant(0), false, false, false) == Level::Low);
    REQUIRE(led.update(Instant(100), false, true, true) == Level::High);
    REQUIRE(led.update(Instant(220), false, false, false) == Level::High);
    REQUIRE(led.update(Instant(260), true, false, true) == Level::Low);
}

TEST_CASE("A direction change starts a finite activity burst through clock rollover")
{
    StatusLedArbiter led{NodeId(1)};
    REQUIRE(led.update(Instant(UINT32_MAX - 29), false, false, true) == Level::High);
    REQUIRE(led.update(Instant(49), false, false, false) == Level::High);
    REQUIRE(led.update(Instant(50), false, false, false) == Level::Low);
    REQUIRE(led.update(Instant(450), false, false, false) == Level::Low);
    REQUIRE(led.update(Instant(UINT32_MAX - 29), false, false, false) == Level::Low);
}
