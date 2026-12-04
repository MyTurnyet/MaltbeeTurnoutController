#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "domain/CommandLineParser.h"
#include "domain/ParsedCommand.h"
#include "domain/TurnoutId.h"
#include "domain/TurnoutPosition.h"
#include "domain/Level.h"

TEST_CASE("parses id command")
{
    ParsedCommand command = CommandLineParser::parse("id 5");

    REQUIRE(command.type() == CommandType::SetId);
    REQUIRE(command.nodeId() == 5);
}

TEST_CASE("rejects id with a non-numeric argument")
{
    REQUIRE(CommandLineParser::parse("id abc").type() == CommandType::Invalid);
}

TEST_CASE("rejects id with a missing argument")
{
    REQUIRE(CommandLineParser::parse("id").type() == CommandType::Invalid);
}

TEST_CASE("parses wifi command")
{
    ParsedCommand command = CommandLineParser::parse("wifi MySSID MyPass");

    REQUIRE(command.type() == CommandType::SetWifi);
    REQUIRE(command.wifiSsid() == "MySSID");
    REQUIRE(command.wifiPassword() == "MyPass");
}

TEST_CASE("parses broker command")
{
    ParsedCommand command = CommandLineParser::parse("broker 192.168.1.5 1883");

    REQUIRE(command.type() == CommandType::SetBroker);
    REQUIRE(command.brokerHost() == "192.168.1.5");
    REQUIRE(command.brokerPort() == 1883);
}

TEST_CASE("rejects broker with a non-numeric port")
{
    REQUIRE(CommandLineParser::parse("broker host.example.com abc").type() == CommandType::Invalid);
}

TEST_CASE("rejects explicit TCP broker ports outside the supported range")
{
    REQUIRE(CommandLineParser::parse("broker mqtt.local 0").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse("broker mqtt.local 65536").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse("broker mqtt.local 65535").type() == CommandType::SetBroker);
}

TEST_CASE("accepts a blank serial fallback host for broker discovery")
{
    const auto command = CommandLineParser::parse("broker \"\" 1883");

    REQUIRE(command.type() == CommandType::SetBroker);
    REQUIRE(command.brokerHost().empty());
    REQUIRE(command.brokerPort() == 1883);
}

TEST_CASE("rejects malformed Wi-Fi input without including the credentials in the error")
{
    auto extra = CommandLineParser::parse("wifi layout test-secret extra");
    REQUIRE(extra.type() == CommandType::Invalid);
    REQUIRE(extra.invalidReason().find("test-secret") == std::string::npos);

    auto unclosed = CommandLineParser::parse("wifi layout \"test-secret");
    REQUIRE(unclosed.type() == CommandType::Invalid);
    REQUIRE(unclosed.invalidReason().find("test-secret") == std::string::npos);
}

TEST_CASE("parses turnout command")
{
    ParsedCommand command = CommandLineParser::parse(
        "turnout 1 pin 13 orientation normal");

    REQUIRE(command.type() == CommandType::SetTurnout);
    REQUIRE(command.turnoutIndex() == 0);
    REQUIRE(command.turnoutConfig().id() == TurnoutId(1));
    REQUIRE(command.turnoutConfig().outputPin() == 13);
    REQUIRE(command.turnoutConfig().orientation().toLevel(TurnoutPosition::closed()) == Level::Low);
}

TEST_CASE("parses turnout command with inverted orientation")
{
    ParsedCommand command = CommandLineParser::parse(
        "turnout 8 pin -1 orientation inverted");

    REQUIRE(command.type() == CommandType::SetTurnout);
    REQUIRE(command.turnoutIndex() == 7);
    REQUIRE(command.turnoutConfig().outputPin() == -1);
    REQUIRE(command.turnoutConfig().orientation().toLevel(TurnoutPosition::closed()) == Level::High);
}

TEST_CASE("legacy turnout commands accept and discard removed GPIO and timing values")
{
    ParsedCommand command = CommandLineParser::parse(
        "turnout 1 pin 13 fb 999 orientation inverted settle -1 timeout 0");

    REQUIRE(command.type() == CommandType::SetTurnout);
    REQUIRE(command.turnoutIndex() == 0);
    REQUIRE(command.turnoutConfig().outputPin() == 13);
    REQUIRE(command.turnoutConfig().orientation().isInverted());
}

TEST_CASE("legacy turnout commands still require keywords and integer arguments")
{
    REQUIRE(CommandLineParser::parse(
        "turnout 1 pin 13 sensor 36 orientation normal settle 50 timeout 200").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse(
        "turnout 1 pin 13 fb 36x orientation normal settle 50 timeout 200").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse(
        "turnout 1 pin 13 fb 36 orientation normal settle slow timeout 200").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse(
        "turnout 1 pin 13 fb 36 orientation normal settle 50 timeout 200ms").type() == CommandType::Invalid);
}

TEST_CASE("rejects turnout number out of range")
{
    REQUIRE(CommandLineParser::parse(
        "turnout 9 pin 13 orientation normal").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse(
        "turnout 0 pin 13 orientation normal").type() == CommandType::Invalid);
}

TEST_CASE("rejects turnout with unknown orientation")
{
    REQUIRE(CommandLineParser::parse(
        "turnout 1 pin 13 orientation sideways").type() == CommandType::Invalid);
}

TEST_CASE("rejects malformed turnout command")
{
    REQUIRE(CommandLineParser::parse(
        "turnout 1 pinx 13 orientation normal").type() == CommandType::Invalid);
}

TEST_CASE("parses show, save, and reboot commands")
{
    REQUIRE(CommandLineParser::parse("show").type() == CommandType::Show);
    REQUIRE(CommandLineParser::parse("save").type() == CommandType::Save);
    REQUIRE(CommandLineParser::parse("reboot").type() == CommandType::Reboot);
}

TEST_CASE("rejects an empty or blank line")
{
    REQUIRE(CommandLineParser::parse("").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse("   ").type() == CommandType::Invalid);
}

TEST_CASE("rejects an unrecognized command")
{
    REQUIRE(CommandLineParser::parse("banana").type() == CommandType::Invalid);
}

TEST_CASE("parses wifi command with a quoted ssid containing spaces")
{
    ParsedCommand command = CommandLineParser::parse("wifi \"Layout Room\" MyPass");

    REQUIRE(command.type() == CommandType::SetWifi);
    REQUIRE(command.wifiSsid() == "Layout Room");
    REQUIRE(command.wifiPassword() == "MyPass");
}

TEST_CASE("parses wifi command with a quoted password containing spaces")
{
    ParsedCommand command = CommandLineParser::parse("wifi MySSID \"blue caboose 42\"");

    REQUIRE(command.type() == CommandType::SetWifi);
    REQUIRE(command.wifiSsid() == "MySSID");
    REQUIRE(command.wifiPassword() == "blue caboose 42");
}

TEST_CASE("parses wifi command with both ssid and password quoted")
{
    ParsedCommand command = CommandLineParser::parse("wifi \"Layout Room\" \"blue caboose 42\"");

    REQUIRE(command.type() == CommandType::SetWifi);
    REQUIRE(command.wifiSsid() == "Layout Room");
    REQUIRE(command.wifiPassword() == "blue caboose 42");
}

TEST_CASE("parses a legacy turnout command used by existing scripts")
{
    ParsedCommand command = CommandLineParser::parse("turnout 1 pin 13 fb 36 orientation normal settle 50 timeout 200");

    REQUIRE(command.type() == CommandType::SetTurnout);
    REQUIRE(command.turnoutIndex() == 0);
}

TEST_CASE("parses address command")
{
    ParsedCommand command = CommandLineParser::parse("address 3 41");

    REQUIRE(command.type() == CommandType::SetLocoNetAddress);
    REQUIRE(command.turnoutIndex() == 2);
    REQUIRE(command.locoNetAddress() == 41);
}

TEST_CASE("parses address command that clears an address")
{
    ParsedCommand command = CommandLineParser::parse("address 1 0");

    REQUIRE(command.type() == CommandType::SetLocoNetAddress);
    REQUIRE(command.locoNetAddress() == 0);
}

TEST_CASE("rejects address with a turnout number outside 1-8")
{
    REQUIRE(CommandLineParser::parse("address 0 5").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse("address 9 5").type() == CommandType::Invalid);
}

TEST_CASE("rejects address with non-numeric arguments")
{
    REQUIRE(CommandLineParser::parse("address one 5").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse("address 1 five").type() == CommandType::Invalid);
}

TEST_CASE("rejects address with the wrong number of arguments")
{
    REQUIRE(CommandLineParser::parse("address 1").type() == CommandType::Invalid);
    REQUIRE(CommandLineParser::parse("address 1 5 6").type() == CommandType::Invalid);
}
