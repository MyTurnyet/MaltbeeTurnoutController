#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>
#include <array>

#include "domain/NodeConfig.h"
#include "domain/NodeId.h"
#include "domain/WifiCredentials.h"
#include "domain/BrokerAddress.h"
#include "domain/TurnoutConfig.h"
#include "domain/TurnoutId.h"
#include "domain/Orientation.h"

namespace
{
TurnoutConfig makeTurnoutConfig(int id, int outputPin)
{
    return TurnoutConfig(TurnoutId(id), outputPin, Orientation::normal());
}

std::array<TurnoutConfig, 8> validTurnouts()
{
    return {
        makeTurnoutConfig(1, 13),
        makeTurnoutConfig(2, 14),
        makeTurnoutConfig(3, 27),
        makeTurnoutConfig(4, 26),
        makeTurnoutConfig(5, 25),
        makeTurnoutConfig(6, 33),
        makeTurnoutConfig(7, 32),
        makeTurnoutConfig(8, 4)
    };
}
}

TEST_CASE("NodeConfig reports the fields it was constructed with")
{
    NodeConfig config(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    REQUIRE(config.id() == NodeId(3));
    REQUIRE(config.wifi() == WifiCredentials("ssid", "pw"));
    REQUIRE(config.broker() == BrokerAddress("host", 1883));
    REQUIRE(config.turnouts()[0] == makeTurnoutConfig(1, 13));
    REQUIRE(config.turnouts()[7] == makeTurnoutConfig(8, 4));
}

TEST_CASE("withId returns a new config with only the id changed")
{
    NodeConfig config(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    NodeConfig updated = config.withId(NodeId(5));

    REQUIRE(updated.id() == NodeId(5));
    REQUIRE(updated.wifi() == config.wifi());
    REQUIRE(updated.broker() == config.broker());
    REQUIRE(config.id() == NodeId(3));
}

TEST_CASE("withWifi returns a new config with only the wifi credentials changed")
{
    NodeConfig config(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    NodeConfig updated = config.withWifi(WifiCredentials("newSsid", "newPw"));

    REQUIRE(updated.wifi() == WifiCredentials("newSsid", "newPw"));
    REQUIRE(updated.id() == config.id());
    REQUIRE(config.wifi() == WifiCredentials("ssid", "pw"));
}

TEST_CASE("withBroker returns a new config with only the broker address changed")
{
    NodeConfig config(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    NodeConfig updated = config.withBroker(BrokerAddress("newHost", 8883));

    REQUIRE(updated.broker() == BrokerAddress("newHost", 8883));
    REQUIRE(updated.id() == config.id());
    REQUIRE(config.broker() == BrokerAddress("host", 1883));
}

TEST_CASE("withTurnout replaces exactly the targeted index, others unchanged")
{
    NodeConfig config(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());
    TurnoutConfig replacement = makeTurnoutConfig(2, 999);

    NodeConfig updated = config.withTurnout(1, replacement);

    REQUIRE(updated.turnouts()[1] == replacement);
    REQUIRE(updated.turnouts()[0] == makeTurnoutConfig(1, 13));
    REQUIRE(updated.turnouts()[2] == makeTurnoutConfig(3, 27));
    REQUIRE(config.turnouts()[1] == makeTurnoutConfig(2, 14));
}

TEST_CASE("factoryDefault produces an unconfigured node with 8 sequential turnout ids")
{
    NodeConfig defaultConfig = NodeConfig::factoryDefault();

    REQUIRE(defaultConfig.id() == NodeId(0));
    REQUIRE(defaultConfig.wifi() == WifiCredentials("", ""));
    REQUIRE(defaultConfig.broker() == BrokerAddress("", 1883));
    REQUIRE(defaultConfig.turnouts()[0].id() == TurnoutId(1));
    REQUIRE(defaultConfig.turnouts()[7].id() == TurnoutId(8));
}

TEST_CASE("validate accepts a config with a valid id and no pin conflicts")
{
    NodeConfig config(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    REQUIRE(config.validate().empty());
}

TEST_CASE("validate rejects an out-of-range node id")
{
    NodeConfig tooLow(NodeId(0), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());
    NodeConfig tooHigh(NodeId(17), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    REQUIRE(tooLow.validate().size() == 1);
    REQUIRE(tooLow.validate()[0] == ConfigError{"Node id out of range (must be 1-16)"});
    REQUIRE(tooHigh.validate().size() == 1);
}

TEST_CASE("validate rejects two turnouts claiming the same pin")
{
    std::array<TurnoutConfig, 8> turnouts = validTurnouts();
    turnouts[1] = makeTurnoutConfig(2, 13);
    NodeConfig config(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), turnouts);

    std::vector<ConfigError> errors = config.validate();

    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0] == ConfigError{"Pin 13 used by more than one turnout"});
}

TEST_CASE("validate does not flag sentinel pin -1 as a conflict")
{
    NodeConfig defaultConfig = NodeConfig::factoryDefault();

    std::vector<ConfigError> errors = defaultConfig.validate();

    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0] == ConfigError{"Node id out of range (must be 1-16)"});
}

TEST_CASE("factoryDefault fails validate, since it still needs commissioning")
{
    REQUIRE_FALSE(NodeConfig::factoryDefault().validate().empty());
}

TEST_CASE("NodeConfigs with equal fields are equal")
{
    NodeConfig a(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());
    NodeConfig b(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    REQUIRE(a == b);
}

TEST_CASE("NodeConfigs differing only by id are not equal")
{
    NodeConfig a(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());
    NodeConfig b(NodeId(4), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());

    REQUIRE(a != b);
}

namespace
{
NodeConfig validConfig()
{
    return NodeConfig(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), validTurnouts());
}
}

TEST_CASE("validate rejects reserved and input-only direction pins")
{
    for (int pin : {-2, 0, 1, 2, 3, 5, 6, 12, 15, 20, 21, 22, 23, 24, 28, 31, 34, 35, 36, 39, 40})
    {
        CAPTURE(pin);
        REQUIRE_FALSE(validConfig().withTurnout(0, makeTurnoutConfig(1, pin)).validate().empty());
    }
}

TEST_CASE("GPIOs formerly used for feedback can be assigned as outputs when output-capable")
{
    const auto config = NodeConfig::factoryDefault().withId(NodeId(3));
    for (int pin : {16, 17, 18, 19})
    {
        CAPTURE(pin);
        REQUIRE(config.withTurnout(0, makeTurnoutConfig(1, pin)).validate().empty());
    }
}

TEST_CASE("LocoNet addresses default to unconfigured (0) for every turnout")
{
    NodeConfig config = validConfig();

    for (int address : config.locoNetAddresses())
    {
        REQUIRE(address == 0);
    }
}

TEST_CASE("withLocoNetAddress returns a new config with only that turnout's address changed")
{
    NodeConfig config = validConfig();

    NodeConfig updated = config.withLocoNetAddress(2, 41);

    REQUIRE(updated.locoNetAddresses()[2] == 41);
    REQUIRE(updated.locoNetAddresses()[1] == 0);
    REQUIRE(config.locoNetAddresses()[2] == 0);
    REQUIRE(updated.id() == config.id());
}

TEST_CASE("the other with-methods keep the LocoNet addresses")
{
    NodeConfig config = validConfig().withLocoNetAddress(0, 7);

    REQUIRE(config.withId(NodeId(4)).locoNetAddresses()[0] == 7);
    REQUIRE(config.withWifi(WifiCredentials("a", "b")).locoNetAddresses()[0] == 7);
    REQUIRE(config.withBroker(BrokerAddress("h", 1)).locoNetAddresses()[0] == 7);
    REQUIRE(config.withTurnout(1, makeTurnoutConfig(2, 110)).locoNetAddresses()[0] == 7);
}

TEST_CASE("configs differing only in a LocoNet address are not equal")
{
    REQUIRE(validConfig() != validConfig().withLocoNetAddress(0, 5));
}

TEST_CASE("validate accepts unconfigured and in-range LocoNet addresses")
{
    NodeConfig config = validConfig().withLocoNetAddress(0, 1).withLocoNetAddress(1, 2048);

    REQUIRE(config.validate().empty());
}

TEST_CASE("validate rejects a LocoNet address above 2048")
{
    std::vector<ConfigError> errors = validConfig().withLocoNetAddress(0, 2049).validate();

    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0].message == "Turnout 1 LocoNet address out of range (must be 0 or 1-2048)");
}

TEST_CASE("validate rejects a negative LocoNet address")
{
    std::vector<ConfigError> errors = validConfig().withLocoNetAddress(3, -1).validate();

    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0].message == "Turnout 4 LocoNet address out of range (must be 0 or 1-2048)");
}

TEST_CASE("validate rejects two turnouts sharing a LocoNet address")
{
    std::vector<ConfigError> errors = validConfig().withLocoNetAddress(0, 9).withLocoNetAddress(5, 9).validate();

    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0].message == "LocoNet address 9 used by turnouts 1 and 6");
}

TEST_CASE("validate allows many turnouts to be unconfigured at once")
{
    REQUIRE(validConfig().withLocoNetAddress(0, 9).validate().empty());
}

TEST_CASE("one MQTT mapping filters incomplete channels without changing their saved settings")
{
    const auto config = NodeConfig::factoryDefault().withId(NodeId(3))
        .withLocoNetAddress(0, 41)
        .withTurnout(1, TurnoutConfig(TurnoutId(2), 14, Orientation::normal()))
        .withTurnout(2, TurnoutConfig(TurnoutId(3), 27, Orientation::normal()))
        .withLocoNetAddress(2, 43);

    REQUIRE(config.validate().empty());
    REQUIRE(config.mqttTurnoutAddresses() == std::array<int, 8>{0, 0, 43, 0, 0, 0, 0, 0});
    REQUIRE(config.locoNetAddresses()[0] == 41);
}
