#include <catch2/catch_test_macros.hpp>

#include "adapters/MqttRecoveryEpoch.h"

namespace
{
struct Link
{
    uint32_t connectionEpoch() const { return generation; }
    uint32_t generation = 1;
};
}

TEST_CASE("MQTT recovery detects a reconnect even if the link is still connected")
{
    Link link;
    MqttRecoveryEpoch epoch;
    REQUIRE(epoch.observe(link, true).discardPending);
    REQUIRE_FALSE(epoch.observe(link, true).discardPending);

    ++link.generation;
    const auto observed = epoch.observe(link, true);
    REQUIRE(observed.discardPending);
    REQUIRE(observed.canStageDirections);
}

TEST_CASE("MQTT recovery forgets directions on disconnect and requires the connection API")
{
    Link link;
    MqttRecoveryEpoch epoch;
    REQUIRE(epoch.observe(link, true).canStageDirections);
    const auto disconnected = epoch.observe(link, false);
    REQUIRE(disconnected.discardPending);
    REQUIRE_FALSE(disconnected.canStageDirections);
    REQUIRE(epoch.observe(link, true).discardPending);

    struct LegacyLink {} legacy;
    REQUIRE_FALSE(epoch.observe(legacy, true).canStageDirections);
}
