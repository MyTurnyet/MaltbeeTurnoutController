#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

#include "adapters/DirectionSnapshotRecord.h"
#include "domain/LocalDirectionRecovery.h"
#include "domain/TurnoutRegistry.h"
#include "support/FakePositionReporter.h"

namespace
{
NodeConfig wiredConfig()
{
    return NodeConfig::factoryDefault()
        .withId(NodeId(1))
        .withTurnout(0, TurnoutConfig(TurnoutId(1), 4, Orientation::normal()))
        .withLocoNetAddress(0, 123)
        .withTurnout(1, TurnoutConfig(TurnoutId(2), 13, Orientation::inverted()));
}

struct RecordingOutput : DigitalOutput
{
    RecordingOutput(std::vector<std::string>& events, std::string name)
        : events(events), name(std::move(name))
    {
    }

    void write(Level level) override
    {
        if (interruptWrite)
        {
            throw std::runtime_error("interrupted GPIO write");
        }
        events.push_back(name + (level == Level::High ? " high" : " low"));
    }

    std::vector<std::string>& events;
    std::string name;
    bool interruptWrite = false;
};

struct RecordingStore : DirectionStore
{
    explicit RecordingStore(std::vector<std::string>& events) : events(events)
    {
    }

    DirectionLoadResult load() override
    {
        if (readFailure)
        {
            return {DirectionLoadStatus::ReadError, std::nullopt};
        }
        return {saved ? DirectionLoadStatus::Loaded : DirectionLoadStatus::Missing, saved};
    }

    DirectionWriteResult save(const DirectionSnapshot& snapshot) override
    {
        events.push_back("save");
        if (nextWrite == DirectionWriteResult::Committed || changeOnFailure)
        {
            saved = snapshot;
        }
        return nextWrite;
    }

    std::vector<std::string>& events;
    std::optional<DirectionSnapshot> saved;
    DirectionWriteResult nextWrite = DirectionWriteResult::Committed;
    bool readFailure = false;
    bool changeOnFailure = false;
};

struct Recovery
{
    const NodeConfig config = wiredConfig();
    std::vector<std::string> events;
    RecordingStore store{events};
    RecordingOutput first{events, "first"};
    RecordingOutput second{events, "second"};
    RecordingOutput unused{events, "unused"};
    RecordingOutput standby{events, "standby"};
    MotorDriverEnable bridge{standby};
    FakePositionReporter reporter;
    TurnoutRegistry registry{config, {
        Turnout(TurnoutId(101), first, Orientation::normal(), reporter),
        Turnout(TurnoutId(102), second, Orientation::inverted(), reporter),
        Turnout(TurnoutId(103), unused, Orientation::normal(), reporter),
        Turnout(TurnoutId(104), unused, Orientation::normal(), reporter),
        Turnout(TurnoutId(105), unused, Orientation::normal(), reporter),
        Turnout(TurnoutId(106), unused, Orientation::normal(), reporter),
        Turnout(TurnoutId(107), unused, Orientation::normal(), reporter),
        Turnout(TurnoutId(108), unused, Orientation::normal(), reporter)
    }, store, bridge};

    void persistInitialDirections()
    {
        DirectionSnapshot snapshot(config);
        snapshot.setPosition(0, TurnoutPosition::closed());
        snapshot.setPosition(1, TurnoutPosition::closed());
        store.saved = snapshot;
    }
};
}

TEST_CASE("the direction record binds commands to wiring, but not network credentials")
{
    const NodeConfig config = wiredConfig();
    DirectionSnapshot snapshot(config);
    snapshot.setPosition(0, TurnoutPosition::thrown());
    snapshot.setPosition(1, TurnoutPosition::closed());
    const auto encoded = DirectionSnapshotRecord::encode(snapshot);
    REQUIRE(encoded);
    const auto restored = DirectionSnapshotRecord::decode(*encoded);
    REQUIRE(restored);
    CHECK(restored->matches(config.withWifi(WifiCredentials("new", "")).withBroker(BrokerAddress("new.local", 1884))));
    CHECK_FALSE(restored->matches(config.withLocoNetAddress(0, 124)));
    CHECK_FALSE(restored->matches(config.withId(NodeId(2))));
    CHECK_FALSE(restored->matches(config.withTurnout(0, TurnoutConfig(TurnoutId(1), 14, Orientation::normal()))));
    CHECK_FALSE(restored->matches(config.withTurnout(0, TurnoutConfig(TurnoutId(1), 4, Orientation::inverted()))));
    CHECK(restored->knownChannels() == 0b11);
    CHECK(restored->position(0) == TurnoutPosition::thrown());
    CHECK(restored->position(1) == TurnoutPosition::closed());
    CHECK_FALSE(restored->position(2));

    auto corrupted = *encoded;
    corrupted.back() ^= 1;
    CHECK_FALSE(DirectionSnapshotRecord::decode(corrupted));
}

TEST_CASE_METHOD(Recovery, "a complete matching snapshot initializes wired GPIOs before enabling the bridges")
{
    persistInitialDirections();
    registry.begin();

    CHECK(registry.enabled());
    CHECK(events == std::vector<std::string>{"standby low", "first low", "second high", "standby high"});
    CHECK(reporter.reports().empty());
}

TEST_CASE_METHOD(Recovery, "recovery requires fresh addressed directions and a local direction")
{
    registry.begin();
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    registry.tick();
    CHECK(registry.awaitingDirections() == 0b10);
    CHECK_FALSE(registry.enabled());
    CHECK(reporter.reports().empty());
    REQUIRE(registry.stageLocalDirection(2, TurnoutPosition::thrown()));
    registry.discardRemoteRecoveryDirections();
    registry.tick();
    CHECK(registry.awaitingDirections() == 0b01);
    CHECK_FALSE(registry.enabled());

    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    registry.tick();
    CHECK(registry.enabled());
    CHECK(events == std::vector<std::string>{"standby low", "save", "first high", "second low", "standby high"});
}

TEST_CASE_METHOD(Recovery, "a remapped record and a partial record cannot enable the bridges")
{
    auto different = config.withLocoNetAddress(0, 124);
    DirectionSnapshot snapshot(different);
    snapshot.setPosition(0, TurnoutPosition::closed());
    snapshot.setPosition(1, TurnoutPosition::closed());
    store.saved = snapshot;
    registry.begin();

    CHECK(registry.recoveryStatus() == TurnoutRegistry::RecoveryStatus::Mismatched);
    CHECK(registry.awaitingDirections() == 0b11);
    CHECK_FALSE(registry.enabled());
}

TEST_CASE_METHOD(Recovery, "a commissioning-only write restores addressless directions but not partial MQTT data")
{
    DirectionSnapshot partial(config);
    partial.setPosition(0, TurnoutPosition::closed());
    store.saved = partial;

    REQUIRE(saveLocalRecoveryDirection(store, config, 2, TurnoutPosition::thrown()) == DirectionWriteResult::Committed);
    REQUIRE(store.saved);
    CHECK_FALSE(store.saved->position(0));
    CHECK(store.saved->position(1) == TurnoutPosition::thrown());
    registry.begin();
    CHECK(registry.awaitingDirections() == 0b01);
    CHECK_FALSE(registry.enabled());
}

TEST_CASE_METHOD(Recovery, "offline local edits require resetting a complete snapshot")
{
    persistInitialDirections();
    CHECK(saveLocalRecoveryDirection(store, config, 2, TurnoutPosition::thrown()) == DirectionWriteResult::Unchanged);
    CHECK(events.empty());
    REQUIRE(resetSavedDirections(store, config) == DirectionWriteResult::Committed);
    REQUIRE(saveLocalRecoveryDirection(store, config, 2, TurnoutPosition::thrown()) == DirectionWriteResult::Committed);
    CHECK(store.saved->knownChannels() == 0b10);
}

TEST_CASE_METHOD(Recovery, "normal operation commits one changed snapshot before any GPIO change")
{
    persistInitialDirections();
    registry.begin();
    events.clear();
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    registry.command(TurnoutId(102), TurnoutPosition::thrown());
    const auto changed = registry.tick();

    CHECK(changed.changedChannels == 0b11);
    CHECK(events == std::vector<std::string>{"save", "first high", "second low"});
    REQUIRE(store.saved);
    CHECK(store.saved->position(0) == TurnoutPosition::thrown());
    CHECK(store.saved->position(1) == TurnoutPosition::thrown());
    events.clear();

    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    const auto repeated = registry.tick();
    CHECK(repeated.changedChannels == 0);
    CHECK(repeated.appliedChannels == 0b01);
    CHECK(events == std::vector<std::string>{"first high"});
}

TEST_CASE_METHOD(Recovery, "restart after a committed but interrupted actuation uses durable intent")
{
    persistInitialDirections();
    registry.begin();
    events.clear();
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    first.interruptWrite = true;
    REQUIRE_THROWS_AS(registry.tick(), std::runtime_error);
    CHECK(events == std::vector<std::string>{"save"});
    CHECK(reporter.reports().empty());

    Recovery restarted;
    restarted.store.saved = store.saved;
    restarted.registry.begin();
    CHECK(restarted.events == std::vector<std::string>{"standby low", "first high", "second high", "standby high"});
    CHECK(restarted.registry.appliedDirection(1) == TurnoutPosition::thrown());
}

TEST_CASE_METHOD(Recovery, "verified unchanged storage keeps outputs and rejects the attempted direction")
{
    persistInitialDirections();
    registry.begin();
    events.clear();
    store.nextWrite = DirectionWriteResult::Unchanged;
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    const auto result = registry.tick();

    CHECK(result.persistence == DirectionWriteResult::Unchanged);
    CHECK(result.appliedChannels == 0);
    CHECK(registry.enabled());
    CHECK(events == std::vector<std::string>{"save"});
    CHECK(reporter.reports().empty());
}

TEST_CASE_METHOD(Recovery, "an unverifiable write disables the bridges and suppresses reports")
{
    persistInitialDirections();
    registry.begin();
    events.clear();
    store.nextWrite = DirectionWriteResult::Unchanged;
    store.changeOnFailure = true;
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    const auto result = registry.tick();
    registry.reportAll();

    CHECK(result.persistence == DirectionWriteResult::Indeterminate);
    CHECK(registry.recoveryStatus() == TurnoutRegistry::RecoveryStatus::Indeterminate);
    CHECK_FALSE(registry.enabled());
    CHECK(events == std::vector<std::string>{"save", "standby low"});
    CHECK(reporter.reports().empty());
}

TEST_CASE_METHOD(Recovery, "blocked recovery and unsuccessful persistence never enable the bridges")
{
    registry.begin();
    REQUIRE(registry.stageLocalDirection(2, TurnoutPosition::closed()));
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    registry.tick(true);
    CHECK_FALSE(registry.enabled());
    CHECK(events == std::vector<std::string>{"standby low"});

    REQUIRE(registry.stageLocalDirection(2, TurnoutPosition::closed()));
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    store.nextWrite = DirectionWriteResult::Unchanged;
    registry.tick();
    CHECK_FALSE(registry.enabled());
    CHECK(events == std::vector<std::string>{"standby low", "save"});
}

TEST_CASE_METHOD(Recovery, "a write with uncertain durability is unsafe even if read-back shows the old record")
{
    persistInitialDirections();
    registry.begin();
    events.clear();
    store.nextWrite = DirectionWriteResult::Indeterminate;
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    const auto result = registry.tick();

    CHECK(result.persistence == DirectionWriteResult::Indeterminate);
    CHECK_FALSE(registry.appliedDirection(1));
    CHECK(registry.awaitingDirections() == 0b11);
    CHECK(events == std::vector<std::string>{"save", "standby low"});
}

TEST_CASE_METHOD(Recovery, "an explicit reset disables the bridges after durably forgetting directions")
{
    persistInitialDirections();
    registry.begin();
    events.clear();

    REQUIRE(registry.resetDirections() == DirectionWriteResult::Committed);
    CHECK(store.saved->knownChannels() == 0);
    CHECK(registry.awaitingDirections() == 0b11);
    CHECK(events == std::vector<std::string>{"save", "standby low"});
}

TEST_CASE_METHOD(Recovery, "a failed recovery write is not retried before another direction arrives")
{
    registry.begin();
    REQUIRE(registry.stageLocalDirection(2, TurnoutPosition::closed()));
    registry.command(TurnoutId(101), TurnoutPosition::thrown());
    store.nextWrite = DirectionWriteResult::Unchanged;
    registry.tick();
    registry.tick();
    registry.tick();

    CHECK_FALSE(registry.enabled());
    CHECK(events == std::vector<std::string>{"standby low", "save"});
}
