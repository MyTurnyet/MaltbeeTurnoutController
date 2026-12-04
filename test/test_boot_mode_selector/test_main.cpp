#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "domain/BootModeSelector.h"
#include "domain/BootMode.h"
#include "domain/NodeConfig.h"
#include "domain/NodeId.h"
#include "domain/WifiCredentials.h"
#include "domain/BrokerAddress.h"
#include "domain/TurnoutConfig.h"
#include "domain/TurnoutId.h"
#include "domain/Orientation.h"

namespace
{
NodeConfig fullyValidConfig()
{
    Orientation orientation = Orientation::normal();
    std::array<TurnoutConfig, 8> turnouts{
        TurnoutConfig(TurnoutId(1), 13, orientation),
        TurnoutConfig(TurnoutId(2), 14, orientation),
        TurnoutConfig(TurnoutId(3), 27, orientation),
        TurnoutConfig(TurnoutId(4), 26, orientation),
        TurnoutConfig(TurnoutId(5), 25, orientation),
        TurnoutConfig(TurnoutId(6), 33, orientation),
        TurnoutConfig(TurnoutId(7), 32, orientation),
        TurnoutConfig(TurnoutId(8), 4, orientation)};
    return NodeConfig(NodeId(3), WifiCredentials("ssid", "pw"), BrokerAddress("host", 1883), turnouts);
}
}

TEST_CASE("BootModeSelector selects Normal for a fully valid config, no wireless setup request")
{
    REQUIRE(BootModeSelector::select(fullyValidConfig(), false) == BootMode::Normal);
}

TEST_CASE("BootModeSelector selects NeedsCommissioning for the factory default, no wireless setup request")
{
    REQUIRE(BootModeSelector::select(NodeConfig::factoryDefault(), false) == BootMode::NeedsCommissioning);
}

TEST_CASE("BootModeSelector selects NeedsCommissioning for an out-of-range node id alone")
{
    NodeConfig config = fullyValidConfig().withId(NodeId(0));
    REQUIRE(BootModeSelector::select(config, false) == BootMode::NeedsCommissioning);
}

TEST_CASE("BootModeSelector selects NeedsCommissioning for a pin conflict alone")
{
    Orientation orientation = Orientation::normal();
    NodeConfig config = fullyValidConfig().withTurnout(1, TurnoutConfig(TurnoutId(2), 13, orientation));
    REQUIRE(BootModeSelector::select(config, false) == BootMode::NeedsCommissioning);
}

TEST_CASE("BootModeSelector keeps the motor-driver standby GPIO out of normal turnout operation")
{
    NodeConfig config = fullyValidConfig().withTurnout(0,
        TurnoutConfig(TurnoutId(1), 2, Orientation::normal()));

    REQUIRE(BootModeSelector::select(config, false) == BootMode::NeedsCommissioning);
}

TEST_CASE("BootModeSelector selects WirelessSetup when requested, even with a fully valid config")
{
    REQUIRE(BootModeSelector::select(fullyValidConfig(), true) == BootMode::WirelessSetup);
}

TEST_CASE("BootModeSelector selects WirelessSetup when requested, even with an invalid config")
{
    REQUIRE(BootModeSelector::select(NodeConfig::factoryDefault(), true) == BootMode::WirelessSetup);
}

TEST_CASE("An older review draft cannot enable normal boot after a newer config failure")
{
    const StoredConfiguration corrupt{ConfigurationState::Corrupt, std::nullopt, fullyValidConfig()};
    REQUIRE(corrupt.commissioningDraft() == fullyValidConfig());
    REQUIRE(BootModeSelector::select(corrupt, false) == BootMode::NeedsCommissioning);
    REQUIRE(BootModeSelector::select(corrupt, true) == BootMode::WirelessSetup);
}

TEST_CASE("A readable older config remains active when the newer record is absent")
{
    const StoredConfiguration older{ConfigurationState::Older, fullyValidConfig(), std::nullopt};
    REQUIRE(BootModeSelector::select(older, false) == BootMode::Normal);
}
