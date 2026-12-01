#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>

#include "adapters/NodeConfigRecord.h"

TEST_CASE("version 1 keeps its on-flash layout")
{
    // Header, node ID 4, and broker port 1883 in little-endian order.
    NodeConfigRecord::Bytes fixture{'M', 'T', 'C', 1, 4, 0, 0, 0, 0x5b, 0x07, 0, 0};
    const std::array<uint8_t, 21> turnoutFields{
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, // Both pins unwired
        0, 0, 0, 0,                                   // LocoNet address unset
        50, 0, 0, 0, 0xa0, 0x0f, 0, 0,                // Settle 50 ms, timeout 4000 ms
        0                                             // Normal orientation
    };
    for (uint8_t id = 1; id <= 8; ++id)
    {
        fixture.insert(fixture.end(), {id, 0, 0, 0});
        fixture.insert(fixture.end(), turnoutFields.begin(), turnoutFields.end());
    }
    fixture.insert(fixture.end(), {1, 0, 'S', 1, 0, 'P', 1, 0, 'H'});

    const auto config = NodeConfig::factoryDefault().withId(NodeId(4))
        .withWifi(WifiCredentials("S", "P")).withBroker(BrokerAddress("H", 1883));
    REQUIRE(NodeConfigRecord::decode(fixture) == config);
    REQUIRE(NodeConfigRecord::encode(config) == fixture);
}

TEST_CASE("the configuration record round-trips all stored fields")
{
    const NodeConfig input = NodeConfig::factoryDefault()
        .withId(NodeId(12))
        .withWifi(WifiCredentials("Layout Room", "Open \"later\""))
        .withBroker(BrokerAddress("mqtt.local", 13883))
        .withTurnout(0, TurnoutConfig(TurnoutId(1), 13, 36, Orientation::normal(), Duration(0), Duration(4000)))
        .withTurnout(7, TurnoutConfig(TurnoutId(8), -1, 39, Orientation::inverted(), Duration(250), Duration(5000)))
        .withLocoNetAddress(0, 400)
        .withLocoNetAddress(7, 2048);

    const auto encoded = NodeConfigRecord::encode(input);

    REQUIRE(encoded.has_value());
    REQUIRE(NodeConfigRecord::decode(*encoded) == input);
}

TEST_CASE("the record preserves signed settings and timings for subsequent domain validation")
{
    const NodeConfig input = NodeConfig::factoryDefault().withId(NodeId(-1))
        .withTurnout(0, TurnoutConfig(TurnoutId(5), -17, -1, Orientation::inverted(),
            Duration(0xffffffffu), Duration(0x80000000u)))
        .withLocoNetAddress(2, -128);

    const auto encoded = NodeConfigRecord::encode(input);

    REQUIRE(encoded.has_value());
    REQUIRE(NodeConfigRecord::decode(*encoded) == input);
}

TEST_CASE("the configuration record rejects malformed and unsupported encodings")
{
    const auto valid = NodeConfigRecord::encode(NodeConfig::factoryDefault());
    REQUIRE(valid.has_value());

    auto unknownVersion = *valid;
    unknownVersion[3] = 42;
    REQUIRE_FALSE(NodeConfigRecord::decode(unknownVersion).has_value());

    auto wrongMagic = *valid;
    wrongMagic[0] = 0;
    REQUIRE_FALSE(NodeConfigRecord::decode(wrongMagic).has_value());

    auto invalidOrientation = *valid;
    invalidOrientation[36] = 2;
    REQUIRE_FALSE(NodeConfigRecord::decode(invalidOrientation).has_value());

    auto invalidStringLength = *valid;
    invalidStringLength[212] = 0xff;
    REQUIRE_FALSE(NodeConfigRecord::decode(invalidStringLength).has_value());

    auto trailingBytes = *valid;
    trailingBytes.push_back(0);
    REQUIRE_FALSE(NodeConfigRecord::decode(trailingBytes).has_value());

    auto truncated = *valid;
    while (!truncated.empty())
    {
        truncated.pop_back();
        REQUIRE_FALSE(NodeConfigRecord::decode(truncated).has_value());
    }
}

TEST_CASE("the configuration record accepts the legacy string limit and rejects oversized inputs")
{
    const std::string maxString(3999, 'a');
    const NodeConfig config = NodeConfig::factoryDefault();
    const auto atLimit = config.withWifi(WifiCredentials(maxString, maxString)).withBroker(BrokerAddress(maxString, 1883));

    const auto encoded = NodeConfigRecord::encode(atLimit);

    REQUIRE(encoded.has_value());
    REQUIRE(encoded->size() == NodeConfigRecord::kMaxEncodedBytes);
    REQUIRE(NodeConfigRecord::decode(*encoded) == atLimit);
    REQUIRE_FALSE(NodeConfigRecord::encode(config.withWifi(WifiCredentials(maxString + "a", ""))).has_value());
}
