#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "domain/Turnout.h"
#include "support/FakeDigitalOutput.h"
#include "support/FakePositionReporter.h"

TEST_CASE("Turnout reports its id")
{
    FakeDigitalOutput output;
    FakePositionReporter reporter;
    Turnout turnout(TurnoutId(1), output, Orientation::normal(), reporter);

    REQUIRE(turnout.id() == TurnoutId(1));
}

TEST_CASE("begin drives the initial Closed level according to orientation")
{
    FakeDigitalOutput normalOutput;
    FakeDigitalOutput invertedOutput;
    FakePositionReporter reporter;
    Turnout normal(TurnoutId(1), normalOutput, Orientation::normal(), reporter);
    Turnout inverted(TurnoutId(2), invertedOutput, Orientation::inverted(), reporter);

    normal.begin();
    inverted.begin();

    REQUIRE(normalOutput.writeCallCount() == 1);
    REQUIRE(normalOutput.level() == Level::Low);
    REQUIRE(invertedOutput.writeCallCount() == 1);
    REQUIRE(invertedOutput.level() == Level::High);
}

TEST_CASE("a restored logical direction initializes GPIO without announcing a change")
{
    FakeDigitalOutput output;
    FakePositionReporter reporter;
    Turnout turnout(TurnoutId(1), output, Orientation::normal(), reporter);

    turnout.begin(TurnoutPosition::thrown());

    REQUIRE(output.level() == Level::High);
    REQUIRE(reporter.reports().empty());
    turnout.reportCurrent();
    REQUIRE(reporter.reports()[0].position == TurnoutPosition::thrown());
}

TEST_CASE("moveTo reports the commanded position immediately")
{
    FakeDigitalOutput output;
    FakePositionReporter reporter;
    Turnout turnout(TurnoutId(1), output, Orientation::normal(), reporter);

    turnout.moveTo(TurnoutPosition::thrown());

    REQUIRE(output.level() == Level::High);
    REQUIRE(reporter.reports().size() == 1);
    REQUIRE(reporter.reports()[0].id == TurnoutId(1));
    REQUIRE(reporter.reports()[0].position == TurnoutPosition::thrown());
}

TEST_CASE("An inverted turnout reports the same logical position it was commanded")
{
    FakeDigitalOutput output;
    FakePositionReporter reporter;
    Turnout turnout(TurnoutId(1), output, Orientation::inverted(), reporter);
    turnout.begin();

    turnout.moveTo(TurnoutPosition::thrown());
    REQUIRE(output.level() == Level::Low);
    turnout.moveTo(TurnoutPosition::closed());
    REQUIRE(output.level() == Level::High);

    REQUIRE(reporter.reports().size() == 2);
    REQUIRE(reporter.reports()[0].position == TurnoutPosition::thrown());
    REQUIRE(reporter.reports()[1].position == TurnoutPosition::closed());
}

TEST_CASE("Repeating a command does not publish another position")
{
    FakeDigitalOutput output;
    FakePositionReporter reporter;
    Turnout turnout(TurnoutId(1), output, Orientation::normal(), reporter);
    turnout.moveTo(TurnoutPosition::thrown());

    turnout.moveTo(TurnoutPosition::thrown());

    REQUIRE(reporter.reports().size() == 1);
}

TEST_CASE("reportCurrent republishes the last commanded position")
{
    FakeDigitalOutput output;
    FakePositionReporter reporter;
    Turnout turnout(TurnoutId(1), output, Orientation::normal(), reporter);
    turnout.moveTo(TurnoutPosition::thrown());

    turnout.reportCurrent();

    REQUIRE(reporter.reports().size() == 2);
    REQUIRE(reporter.reports()[1].id == TurnoutId(1));
    REQUIRE(reporter.reports()[1].position == TurnoutPosition::thrown());
}
