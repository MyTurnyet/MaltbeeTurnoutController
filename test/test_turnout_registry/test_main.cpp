#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <array>

#include "domain/TurnoutRegistry.h"
#include "support/FakeDigitalOutput.h"
#include "support/FakePositionReporter.h"

namespace
{
struct Turnouts
{
    std::array<FakeDigitalOutput, 8> outputs;
    FakePositionReporter reporter;
    TurnoutRegistry registry{1, {
        Turnout(TurnoutId(101), outputs[0], Orientation::normal(), reporter),
        Turnout(TurnoutId(102), outputs[1], Orientation::normal(), reporter),
        Turnout(TurnoutId(103), outputs[2], Orientation::normal(), reporter),
        Turnout(TurnoutId(104), outputs[3], Orientation::normal(), reporter),
        Turnout(TurnoutId(105), outputs[4], Orientation::normal(), reporter),
        Turnout(TurnoutId(106), outputs[5], Orientation::normal(), reporter),
        Turnout(TurnoutId(107), outputs[6], Orientation::normal(), reporter),
        Turnout(TurnoutId(108), outputs[7], Orientation::normal(), reporter)
    }};
};
}

TEST_CASE_METHOD(Turnouts, "begin initializes each turnout output")
{
    registry.begin();

    for (const auto& output : outputs)
    {
        REQUIRE(output.writeCallCount() == 1);
        REQUIRE(output.level() == Level::Low);
    }
}

TEST_CASE_METHOD(Turnouts, "A buffered command is applied to the right turnout on tick")
{
    registry.command(TurnoutId(103), TurnoutPosition::thrown());
    REQUIRE(outputs[2].writeCallCount() == 0);
    registry.tick();

    REQUIRE(outputs[2].level() == Level::High);
    REQUIRE(outputs[3].writeCallCount() == 0);
    REQUIRE(reporter.reports().size() == 1);
    REQUIRE(reporter.reports()[0].id == TurnoutId(103));
    REQUIRE(reporter.reports()[0].position == TurnoutPosition::thrown());
}

TEST_CASE_METHOD(Turnouts, "A command for a different node's id is dropped")
{
    registry.command(TurnoutId(201), TurnoutPosition::thrown());
    registry.tick();

    REQUIRE(outputs[0].writeCallCount() == 0);
}

TEST_CASE_METHOD(Turnouts, "A command with an out-of-range channel is dropped")
{
    registry.command(TurnoutId(109), TurnoutPosition::thrown());
    registry.tick();

    for (const auto& output : outputs)
    {
        REQUIRE(output.writeCallCount() == 0);
    }
}

TEST_CASE_METHOD(Turnouts, "A newer command overwrites a still-pending slot before tick")
{
    registry.command(TurnoutId(104), TurnoutPosition::thrown());
    registry.command(TurnoutId(104), TurnoutPosition::closed());
    registry.tick();

    REQUIRE(outputs[3].level() == Level::Low);
    REQUIRE(outputs[3].writeCallCount() == 1);
    REQUIRE(reporter.reports().empty());
}

TEST_CASE_METHOD(Turnouts, "TurnoutRegistry satisfies TurnoutCommandSink through a base-class reference")
{
    TurnoutCommandSink& sink = registry;
    sink.command(TurnoutId(105), TurnoutPosition::thrown());
    registry.tick();

    REQUIRE(outputs[4].level() == Level::High);
}

TEST_CASE_METHOD(Turnouts, "reportAll reports every turnout's initial Closed position in id order")
{
    registry.reportAll();

    REQUIRE(reporter.reports().size() == 8);
    for (int channel = 1; channel <= 8; ++channel)
    {
        REQUIRE(reporter.reports()[channel - 1].id == TurnoutId(100 + channel));
        REQUIRE(reporter.reports()[channel - 1].position == TurnoutPosition::closed());
    }
}

TEST_CASE_METHOD(Turnouts, "reportAll republishes the last applied command among the current positions")
{
    registry.command(TurnoutId(102), TurnoutPosition::thrown());
    registry.tick();

    registry.reportAll();

    REQUIRE(reporter.reports().size() == 9);
    REQUIRE(reporter.reports()[1].position == TurnoutPosition::closed());
    REQUIRE(reporter.reports()[2].id == TurnoutId(102));
    REQUIRE(reporter.reports()[2].position == TurnoutPosition::thrown());
}
