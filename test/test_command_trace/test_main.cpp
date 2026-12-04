#include <catch2/catch_test_macros.hpp>

#include "domain/CommandTrace.h"

TEST_CASE("Command trace retains recent events in order under bursts")
{
    CommandTrace trace;
    REQUIRE_FALSE(trace.front());
    trace.record({0, CommandTraceAction::Blocked, 2, 102, true});
    REQUIRE(trace.front()->action == CommandTraceAction::Blocked);
    for (unsigned long index = 1; index <= CommandTrace::kCapacity; ++index)
    {
        trace.record({index, CommandTraceAction::Applied, 2, 102, false});
    }
    REQUIRE(trace.dropped() == 1);
    for (unsigned long index = 1; index <= CommandTrace::kCapacity; ++index)
    {
        REQUIRE(trace.front()->milliseconds == index);
        REQUIRE(trace.front()->address == 102);
        REQUIRE(trace.front()->action == CommandTraceAction::Applied);
        trace.pop();
    }
    REQUIRE_FALSE(trace.front());
}
