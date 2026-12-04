#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/WebFormCommissioningAdapter.h"
#include "domain/CommissioningSession.h"
#include "domain/NodeConfig.h"
#include "domain/NodeId.h"
#include "domain/WifiCredentials.h"
#include "domain/BrokerAddress.h"
#include "domain/TurnoutConfig.h"
#include "domain/TurnoutId.h"
#include "domain/Orientation.h"
#include "domain/SetupFormRenderer.h"
#include "support/FakeConfigStore.h"

namespace
{
NodeConfig seededConfig()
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
    return NodeConfig(NodeId(5), WifiCredentials("Layout Room", "saved password"),
        BrokerAddress("192.168.1.50", 1883), turnouts);
}

WebFormSubmission fullyValidSubmission()
{
    WebFormSubmission form;
    form.nodeId = "3";
    form.wifiSsid = "Layout Room";
    form.wifiPassword = "blue caboose 42";
    form.brokerHost = "192.168.1.50";
    form.brokerPort = "1883";

    NodeConfig seed = seededConfig();
    for (size_t i = 0; i < form.turnouts.size(); ++i)
    {
        form.turnouts[i].pin = std::to_string(seed.turnouts()[i].outputPin());
        form.turnouts[i].orientation = "normal";
    }

    return form;
}
}

TEST_CASE("WebFormCommissioningAdapter applies a fully valid submission and reboots")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission form = fullyValidSubmission();
    form.turnouts[7].orientation = "inverted";
    std::string response = adapter.submit(form);

    REQUIRE(response == "REBOOTING");
    REQUIRE(store.saved().has_value());
    REQUIRE(store.saved()->id().value() == 3);
    REQUIRE(store.saved()->wifi().ssid() == "Layout Room");
    REQUIRE(store.saved()->wifi().password() == "blue caboose 42");
    REQUIRE(store.saved()->broker().host() == "192.168.1.50");
    REQUIRE(store.saved()->broker().port() == 1883);
    REQUIRE(store.saved()->turnouts()[0].outputPin() == 13);
    REQUIRE(store.saved()->turnouts()[7].outputPin() == 4);
    REQUIRE(store.saved()->turnouts()[7].orientation().isInverted());
    REQUIRE(adapter.rebootRequested());
}

TEST_CASE("WebFormCommissioningAdapter has not requested a reboot before submit is called")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    REQUIRE_FALSE(adapter.rebootRequested());
}

TEST_CASE("an unrelated portal edit keeps the saved hostname")
{
    FakeConfigStore store;
    store.save(seededConfig().withBroker(BrokerAddress("broker.shed.local", 1883)));
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    auto form = adapter.currentValues();
    const auto page = SetupFormRenderer::render(form);
    REQUIRE(page.find("name='broker_hostname' value='broker.shed.local'") != std::string::npos);

    form.wifiSsid = "Another Layout Room";
    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->broker() == BrokerAddress("broker.shed.local", 1883));
}

TEST_CASE("portal commissioning can use discovery without a fallback host")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    auto form = fullyValidSubmission();
    form.brokerHost.clear();

    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->broker() == BrokerAddress("", 1883));
}

TEST_CASE("The old empty broker placeholder can be resaved as discovery only")
{
    FakeConfigStore store;
    store.save(seededConfig().withBroker(BrokerAddress("...", 1883)));
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    const auto form = adapter.currentValues();
    REQUIRE(form.brokerHost.empty());
    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->broker() == BrokerAddress("", 1883));
}

TEST_CASE("portal commissioning rejects an invalid fallback address or port")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    auto form = fullyValidSubmission();

    SECTION("a partial IPv4 address")
    {
        form.brokerHost = "192.168..50";
    }
    SECTION("an IPv4 octet above range")
    {
        form.brokerHost = "192.168.256.50";
    }
    SECTION("an explicit port above range")
    {
        form.brokerPort = "65536";
    }
    SECTION("a submitted IPv4 form with a missing octet")
    {
        form.brokerHost.clear();
        form.brokerHostOctets = {"192", "168", "", "50"};
    }
    SECTION("a hostname and a separate IPv4 address")
    {
        form.brokerHost = "shed.local";
        form.brokerHostOctets = {"192", "168", "1", "50"};
    }

    REQUIRE(adapter.submit(form).find("ERROR:") == 0);
    REQUIRE_FALSE(store.saved().has_value());
    REQUIRE_FALSE(adapter.rebootRequested());
}

TEST_CASE("portal commissioning submits a filled IPv4 form using separate octets")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    auto form = fullyValidSubmission();
    form.brokerHost.clear();
    form.brokerHostOctets = {"192", "168", "14", "50"};

    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->broker() == BrokerAddress("192.168.14.50", 1883));
}

TEST_CASE("portal identifies an address-first channel without modifying the stored draft")
{
    FakeConfigStore store;
    store.save(NodeConfig::factoryDefault().withId(NodeId(3)).withLocoNetAddress(3, 44));
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    const auto page = SetupFormRenderer::render(adapter.currentValues());

    REQUIRE(page.find("Turnout 4 has a LocoNet address but no direction GPIO") != std::string::npos);
    REQUIRE(store.saved()->locoNetAddresses()[3] == 44);
}

TEST_CASE("portal rejects malformed fields without echoing submitted text")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    auto form = fullyValidSubmission();
    form.nodeId = "bad-id extra";

    const auto response = adapter.submit(form);
    REQUIRE(response.find("ERROR:") == 0);
    REQUIRE(response.find("bad-id") == std::string::npos);
}

TEST_CASE("WebFormCommissioningAdapter leaves turnout slots with an empty pin unchanged")
{
    FakeConfigStore store;
    store.save(seededConfig());

    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission form;
    form.nodeId = "5";
    form.wifiSsid = "existing";
    form.wifiPassword = "pw";
    form.brokerHost = "10.0.0.1";
    form.brokerPort = "1883";
    form.turnouts[0].pin = "-1";
    form.turnouts[0].orientation = "normal";

    std::string response = adapter.submit(form);

    REQUIRE(response == "REBOOTING");
    REQUIRE(store.saved().has_value());
    REQUIRE(store.saved()->turnouts()[0].outputPin() == -1);
    REQUIRE(store.saved()->turnouts()[1].outputPin() == 14);
    REQUIRE(store.saved()->turnouts()[7].outputPin() == 4);
}

TEST_CASE("WebFormCommissioningAdapter stops at the first error and does not save")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission form = fullyValidSubmission();
    form.brokerPort = "not-a-number";

    std::string response = adapter.submit(form);

    REQUIRE(response.rfind("ERROR", 0) == 0);
    REQUIRE_FALSE(store.saved().has_value());
    REQUIRE_FALSE(adapter.rebootRequested());
}

TEST_CASE("WebFormCommissioningAdapter reports a validation error from save and does not reboot")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission form = fullyValidSubmission();
    form.nodeId = "0"; // invalid: fails NodeConfig::validate()

    std::string response = adapter.submit(form);

    REQUIRE(response.rfind("ERROR", 0) == 0);
    REQUIRE_FALSE(store.saved().has_value());
}

TEST_CASE("WebFormCommissioningAdapter currentValues reflects an empty factory-default config")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission values = adapter.currentValues();

    REQUIRE(values.nodeId == "");
    REQUIRE(values.wifiSsid == "");
    REQUIRE(values.wifiPassword == "");
    REQUIRE(values.brokerHost == "");
    REQUIRE(values.brokerPort == "1883");
    REQUIRE(values.turnouts[0].pin == "");
    REQUIRE(values.turnouts[0].orientation == "");
    REQUIRE(values.turnouts[7].pin == "");
}

TEST_CASE("WebFormCommissioningAdapter currentValues reflects a previously saved config")
{
    FakeConfigStore store;
    store.save(seededConfig());

    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission values = adapter.currentValues();

    REQUIRE(values.nodeId == "5");
    REQUIRE(values.wifiSsid == "Layout Room");
    REQUIRE(values.wifiPassword.empty());
    REQUIRE(values.brokerHost == "192.168.1.50");
    REQUIRE(values.brokerPort == "1883");
    REQUIRE(values.turnouts[0].pin == "13");
    REQUIRE(values.turnouts[0].orientation == "normal");
    REQUIRE(values.turnouts[7].pin == "4");
}

TEST_CASE("WebFormCommissioningAdapter currentValues reflects a saved inverted orientation")
{
    FakeConfigStore store;
    store.save(seededConfig().withTurnout(0,
        TurnoutConfig(TurnoutId(1), 13, Orientation::inverted())));

    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission values = adapter.currentValues();

    REQUIRE(values.turnouts[0].orientation == "inverted");
    REQUIRE(values.turnouts[1].orientation == "normal");
}

TEST_CASE("WebFormCommissioningAdapter applies each turnout's LocoNet address")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.turnouts[0].locoNetAddress = "41";
    form.turnouts[7].locoNetAddress = "48";

    REQUIRE(adapter.submit(form) == "REBOOTING");

    REQUIRE(store.saved()->locoNetAddresses()[0] == 41);
    REQUIRE(store.saved()->locoNetAddresses()[7] == 48);
    REQUIRE(store.saved()->locoNetAddresses()[3] == 0);
}

TEST_CASE("WebFormCommissioningAdapter clears a LocoNet address when its field is blank")
{
    FakeConfigStore store;
    store.save(NodeConfig::factoryDefault().withLocoNetAddress(0, 41));
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.turnouts[0].locoNetAddress = "";

    REQUIRE(adapter.submit(form) == "REBOOTING");

    REQUIRE(store.saved()->locoNetAddresses()[0] == 0);
}

TEST_CASE("WebFormCommissioningAdapter reports a duplicate LocoNet address and does not save")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.turnouts[0].locoNetAddress = "9";
    form.turnouts[1].locoNetAddress = "9";

    std::string response = adapter.submit(form);

    REQUIRE(response.rfind("ERROR", 0) == 0);
    REQUIRE_FALSE(store.saved().has_value());
}

TEST_CASE("WebFormCommissioningAdapter currentValues shows saved LocoNet addresses, blank when unconfigured")
{
    FakeConfigStore store;
    store.save(NodeConfig::factoryDefault().withLocoNetAddress(2, 41));
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission values = adapter.currentValues();

    REQUIRE(values.turnouts[2].locoNetAddress == "41");
    REQUIRE(values.turnouts[0].locoNetAddress == "");
}

TEST_CASE("a blank web password retains the saved credential")
{
    FakeConfigStore store;
    store.save(seededConfig());
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.wifiPassword.clear();

    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi().password() == "saved password");
}

TEST_CASE("a blank web password keeps the stored credential after an unsaved serial edit")
{
    FakeConfigStore store;
    store.save(seededConfig());
    CommissioningSession session(store);
    session.apply(ParsedCommand::setWifi("Layout Room", "unsaved serial password"));
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.wifiPassword.clear();

    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi().password() == "saved password");
}

TEST_CASE("an initial web submission can use an open network")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.wifiPassword.clear();

    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi().password().empty());
}

TEST_CASE("a blank web password aborts save when stored configuration cannot be read")
{
    FakeConfigStore store;
    const NodeConfig saved = seededConfig();
    store.save(saved);
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.wifiPassword.clear();
    store.readFails = true;

    REQUIRE(adapter.submit(form).find("could not read") != std::string::npos);
    REQUIRE(store.saved() == saved);
    REQUIRE(session.draft() == saved);
    REQUIRE_FALSE(adapter.rebootRequested());

    form.wifiPassword = "replacement";
    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi().password() == "replacement");
}

TEST_CASE("a web write failure leaves the draft intact and allows a retry")
{
    FakeConfigStore store;
    const NodeConfig saved = seededConfig();
    store.save(saved);
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    store.writeFails = true;

    REQUIRE(adapter.submit(form).find("could not save") != std::string::npos);
    REQUIRE(store.saved() == saved);
    REQUIRE(session.draft() == saved);
    REQUIRE_FALSE(adapter.rebootRequested());

    store.writeFails = false;
    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi().password() == form.wifiPassword);
}

TEST_CASE("web commissioning explicitly clears a saved password for open Wi-Fi")
{
    FakeConfigStore store;
    store.save(seededConfig());
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.wifiPassword.clear();
    form.clearWifiPassword = true;

    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi().password().empty());
}

TEST_CASE("web commissioning rejects a simultaneous password replacement and clear")
{
    FakeConfigStore store;
    store.save(seededConfig());
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.clearWifiPassword = true;

    std::string response = adapter.submit(form);

    REQUIRE(response.rfind("ERROR", 0) == 0);
    REQUIRE(response.find(form.wifiPassword) == std::string::npos);
    REQUIRE(store.saved()->wifi().password() == "saved password");
    REQUIRE_FALSE(adapter.rebootRequested());
}

TEST_CASE("typed web credentials with quotes persist without entering the response")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.wifiSsid = "Alice's \"Layout\"";
    form.wifiPassword = "a \"quoted\" secret";

    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi() == WifiCredentials("Alice's \"Layout\"", "a \"quoted\" secret"));
}

TEST_CASE("a web submission with a reserved GPIO retains the previous draft")
{
    FakeConfigStore store;
    NodeConfig seed = seededConfig();
    store.save(seed);
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.turnouts[0].pin = "2";

    std::string response = adapter.submit(form);

    REQUIRE(response.find("Turnout 1 output pin 2") != std::string::npos);
    REQUIRE(response.find("blue caboose 42") == std::string::npos);
    REQUIRE(session.draft() == seed);
    REQUIRE(*store.saved() == seed);
    REQUIRE_FALSE(adapter.rebootRequested());

    form.wifiPassword.clear();
    form.turnouts[0].pin = "13";
    REQUIRE(adapter.submit(form) == "REBOOTING");
    REQUIRE(store.saved()->wifi().password() == "saved password");
}

TEST_CASE("a web submission refuses an unknown turnout orientation")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);
    WebFormSubmission form = fullyValidSubmission();
    form.turnouts[0].orientation = "sideways";

    REQUIRE(adapter.submit(form).rfind("ERROR", 0) == 0);
    REQUIRE_FALSE(store.saved().has_value());
    REQUIRE_FALSE(adapter.rebootRequested());
}

TEST_CASE("web form values keep deliberately unwired GPIOs in a saved configuration")
{
    FakeConfigStore store;
    store.save(NodeConfig::factoryDefault().withId(NodeId(5)).withTurnout(0,
        TurnoutConfig(TurnoutId(1), -1, Orientation::normal())));
    CommissioningSession session(store);
    WebFormCommissioningAdapter adapter(session);

    WebFormSubmission values = adapter.currentValues();

    REQUIRE(values.turnouts[0].pin == "-1");
    REQUIRE(values.turnouts[1].pin == "-1");
}
