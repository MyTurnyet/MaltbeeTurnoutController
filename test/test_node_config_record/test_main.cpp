#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <string>

#include "adapters/NodeConfigRecord.h"

TEST_CASE("saves the version 2 layout without feedback or timing fields")
{
    NodeConfigRecord::Bytes fixture{'M', 'T', 'C', 2, 4, 0, 0, 0, 0x5b, 0x07, 0, 0};
    for (uint8_t id = 1; id <= 8; ++id)
    {
        fixture.insert(fixture.end(), {id, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0, 0});
    }
    fixture.insert(fixture.end(), {1, 0, 'S', 1, 0, 'P', 1, 0, 'H'});

    const auto config = NodeConfig::factoryDefault().withId(NodeId(4))
        .withWifi(WifiCredentials("S", "P")).withBroker(BrokerAddress("H", 1883));

    const bool matchesFixture = NodeConfigRecord::encode(config) == fixture;
    REQUIRE(matchesFixture);
    REQUIRE(NodeConfigRecord::decode(fixture) == config);
}

static NodeConfigRecord::Bytes version1Fixture()
{
    // Header, node ID 4, and broker port 1883 in little-endian order.
    NodeConfigRecord::Bytes fixture{'M', 'T', 'C', 1, 4, 0, 0, 0, 0x5b, 0x07, 0, 0};
    const std::array<uint8_t, 21> turnoutFields{
        0xff, 0xff, 0xff, 0xff, // Output unwired
        36, 0, 0, 0,           // Feedback GPIO 36
        0, 0, 0, 0,            // LocoNet address unset
        0xe8, 0x03, 0, 0,      // Settle 1000 ms
        0, 0, 0, 0,            // Timeout 0, which formerly failed domain validation
        0                      // Normal orientation
    };
    for (uint8_t id = 1; id <= 8; ++id)
    {
        fixture.insert(fixture.end(), {id, 0, 0, 0});
        fixture.insert(fixture.end(), turnoutFields.begin(), turnoutFields.end());
    }
    fixture.insert(fixture.end(), {1, 0, 'S', 1, 0, 'P', 1, 0, 'H'});
    fixture[12] = 19;  // First turnout ID
    fixture[16] = 13;  // Output GPIO 13
    fixture[17] = fixture[18] = fixture[19] = 0;
    fixture[24] = 0x90;
    fixture[25] = 0x01; // LocoNet address 400
    fixture[36] = 1;    // Inverted orientation
    return fixture;
}

TEST_CASE("loads version 1 records and discards obsolete feedback and timing")
{
    const auto fixture = version1Fixture();
    const auto config = NodeConfig::factoryDefault().withId(NodeId(4))
        .withWifi(WifiCredentials("S", "P")).withBroker(BrokerAddress("H", 1883))
        .withTurnout(0, TurnoutConfig(TurnoutId(19), 13, Orientation::inverted()))
        .withLocoNetAddress(0, 400);

    REQUIRE(NodeConfigRecord::decodeV1(fixture) == config);
    REQUIRE_FALSE(NodeConfigRecord::decode(fixture).has_value());
}

TEST_CASE("the version 1 decoder rejects the current format and malformed legacy records")
{
    const auto config = NodeConfig::factoryDefault()
        .withWifi(WifiCredentials(std::string(100, 'a'), ""));
    const auto current = NodeConfigRecord::encode(config);
    REQUIRE(current.has_value());
    REQUIRE_FALSE(NodeConfigRecord::decodeV1(*current).has_value());

    auto fixture = version1Fixture();
    fixture[36] = 2;
    REQUIRE_FALSE(NodeConfigRecord::decodeV1(fixture).has_value());

    fixture = version1Fixture();
    fixture.pop_back();
    REQUIRE_FALSE(NodeConfigRecord::decodeV1(fixture).has_value());
}

TEST_CASE("the configuration record round-trips all stored fields")
{
    const NodeConfig input = NodeConfig::factoryDefault()
        .withId(NodeId(12))
        .withWifi(WifiCredentials("Layout Room", "Open \"later\""))
        .withBroker(BrokerAddress("mqtt.local", 13883))
        .withTurnout(0, TurnoutConfig(TurnoutId(1), 13, Orientation::normal()))
        .withTurnout(7, TurnoutConfig(TurnoutId(8), -1, Orientation::inverted()))
        .withLocoNetAddress(0, 400)
        .withLocoNetAddress(7, 2048);

    const auto encoded = NodeConfigRecord::encode(input);

    REQUIRE(encoded.has_value());
    REQUIRE(NodeConfigRecord::decode(*encoded) == input);
}

TEST_CASE("the record preserves signed settings for subsequent domain validation")
{
    const NodeConfig input = NodeConfig::factoryDefault().withId(NodeId(-1))
        .withTurnout(0, TurnoutConfig(TurnoutId(5), -17, Orientation::inverted()))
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
    invalidOrientation[24] = 2;
    REQUIRE_FALSE(NodeConfigRecord::decode(invalidOrientation).has_value());

    auto invalidStringLength = *valid;
    invalidStringLength[116] = 0xff;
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
