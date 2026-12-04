#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <string>

#include "domain/CommandLineParser.h"
#include "domain/CommissioningSession.h"
#include "domain/ParsedCommand.h"
#include "domain/NodeConfig.h"
#include "domain/NodeId.h"
#include "domain/WifiCredentials.h"
#include "domain/BrokerAddress.h"
#include "domain/TurnoutId.h"
#include "domain/TurnoutConfig.h"
#include "domain/Orientation.h"
#include "support/FakeConfigStore.h"

namespace
{
TurnoutConfig makeTurnoutConfig(int id, int outputPin)
{
    return TurnoutConfig(TurnoutId(id), outputPin, Orientation::normal());
}
}

TEST_CASE("CommissioningSession starts from the store's loaded config")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    REQUIRE(session.draft() == NodeConfig::factoryDefault());
}

TEST_CASE("unreadable flash provides a factory draft for recovery")
{
    FakeConfigStore store;
    store.readFails = true;
    CommissioningSession session(store);

    REQUIRE(session.draft() == NodeConfig::factoryDefault());
    REQUIRE_FALSE(session.savedWifiPassword().has_value());
}

TEST_CASE("a failed serial save keeps the draft available for retry")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    session.apply(ParsedCommand::setId(3));
    store.writeFails = true;

    const auto failure = session.apply(ParsedCommand::save());
    REQUIRE(failure.response.find("could not save") != std::string::npos);
    REQUIRE_FALSE(failure.rebootRequested);
    REQUIRE(session.draft().id() == NodeId(3));
    REQUIRE_FALSE(store.saved().has_value());

    store.writeFails = false;
    REQUIRE(session.apply(ParsedCommand::save()).response == "OK: saved");
    REQUIRE(store.load()->id() == NodeId(3));
}

TEST_CASE("apply(SetId) updates the draft id")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    CommissioningResult result = session.apply(ParsedCommand::setId(5));

    REQUIRE(result.response == "OK");
    REQUIRE_FALSE(result.rebootRequested);
    REQUIRE(session.draft().id() == NodeId(5));
}

TEST_CASE("apply(SetWifi) updates the draft wifi credentials")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    session.apply(ParsedCommand::setWifi("MySSID", "MyPass"));

    REQUIRE(session.draft().wifi() == WifiCredentials("MySSID", "MyPass"));
}

TEST_CASE("apply(SetBroker) updates the draft broker address")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    session.apply(ParsedCommand::setBroker("192.168.1.5", 1883));

    REQUIRE(session.draft().broker() == BrokerAddress("192.168.1.5", 1883));
}

TEST_CASE("apply(SetTurnout) updates only the targeted turnout")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    TurnoutConfig config = makeTurnoutConfig(1, 13);

    session.apply(ParsedCommand::setTurnout(0, config));

    REQUIRE(session.draft().turnouts()[0] == config);
}

TEST_CASE("apply(Show) reports the draft config")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    session.apply(ParsedCommand::setId(3));
    session.apply(ParsedCommand::setWifi("MySSID", "MyPass"));
    session.apply(ParsedCommand::setBroker("host", 1883));

    CommissioningResult result = session.apply(ParsedCommand::show());

    REQUIRE_FALSE(result.rebootRequested);
    REQUIRE(result.response.find("id: 3\n") != std::string::npos);
    REQUIRE(result.response.find("wifi: MySSID\n") != std::string::npos);
    REQUIRE(result.response.find("broker: host:1883\n") != std::string::npos);
    REQUIRE(result.response.find("turnout 1: pin=-1 orientation=normal\n") != std::string::npos);
}

TEST_CASE("apply(Save) rejects an invalid draft and does not persist it")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    CommissioningResult result = session.apply(ParsedCommand::save());

    REQUIRE(result.response.rfind("ERROR:", 0) == 0);
    REQUIRE_FALSE(result.rebootRequested);
    REQUIRE(store.load() == NodeConfig::factoryDefault());
}

TEST_CASE("apply(Save) persists a valid draft")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    session.apply(ParsedCommand::setId(3));
    session.apply(ParsedCommand::setTurnout(0, makeTurnoutConfig(1, 13)));

    CommissioningResult result = session.apply(ParsedCommand::save());

    REQUIRE(result.response == "OK: saved");
    REQUIRE_FALSE(result.rebootRequested);
    REQUIRE(store.load()->id() == NodeId(3));
}

TEST_CASE("a serial save refuses to assign a reserved GPIO to a turnout")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    session.apply(CommandLineParser::parse("id 3"));
    session.apply(CommandLineParser::parse("turnout 1 pin 2 orientation normal"));

    CommissioningResult result = session.apply(CommandLineParser::parse("save"));

    REQUIRE(result.response.find("Turnout 1 output pin 2") != std::string::npos);
    REQUIRE_FALSE(store.saved().has_value());
}

TEST_CASE("apply(Reboot) requests a reboot without persisting")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    CommissioningResult result = session.apply(ParsedCommand::reboot());

    REQUIRE(result.response == "REBOOTING");
    REQUIRE(result.rebootRequested);
}

TEST_CASE("apply(Invalid) reports the parser's reason")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    CommissioningResult result = session.apply(ParsedCommand::invalid("bad input"));

    REQUIRE(result.response == "ERROR: bad input");
    REQUIRE_FALSE(result.rebootRequested);
}

TEST_CASE("apply(SetLocoNetAddress) updates the draft address for that turnout")
{
    FakeConfigStore store;
    CommissioningSession session(store);

    CommissioningResult result = session.apply(ParsedCommand::setLocoNetAddress(2, 41));

    REQUIRE(result.response == "OK");
    REQUIRE(session.draft().locoNetAddresses()[2] == 41);
}

TEST_CASE("apply(SetTurnout) keeps the turnout's LocoNet address")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    session.apply(ParsedCommand::setLocoNetAddress(0, 41));

    session.apply(ParsedCommand::setTurnout(0, makeTurnoutConfig(1, 13)));

    REQUIRE(session.draft().locoNetAddresses()[0] == 41);
}

TEST_CASE("apply(Show) reports each turnout's LocoNet address, or that it is unconfigured")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    session.apply(ParsedCommand::setLocoNetAddress(1, 41));

    CommissioningResult result = session.apply(ParsedCommand::show());

    REQUIRE(result.response.find("address 1: (unconfigured)\n") != std::string::npos);
    REQUIRE(result.response.find("address 2: 41\n") != std::string::npos);
}

TEST_CASE("staged address and wiring saves retain channel-specific MQTT warnings")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    session.apply(ParsedCommand::setId(3));
    session.apply(ParsedCommand::setLocoNetAddress(0, 41));
    session.apply(ParsedCommand::setTurnout(1, makeTurnoutConfig(2, 14)));

    REQUIRE(session.apply(ParsedCommand::save()).response.find("OK: saved") == 0);
    REQUIRE(store.saved()->locoNetAddresses()[0] == 41);

    const auto show = session.apply(ParsedCommand::show()).response;
    REQUIRE(show.find("Turnout 1 has a LocoNet address but no direction GPIO") != std::string::npos);
    REQUIRE(show.find("Turnout 2 is wired but has no LocoNet address") != std::string::npos);
}
