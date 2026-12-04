#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

// Compile the ESP32 flash adapter against this suite's NVS stand-in.
#ifndef ARDUINO
#define ARDUINO
#include "adapters/NvsConfigStore.h"
#undef ARDUINO

#include "domain/BootModeSelector.h"
#include "domain/CommissioningSession.h"

namespace
{
NodeConfig olderConfig()
{
    return NodeConfig::factoryDefault().withId(NodeId(4))
        .withWifi(WifiCredentials("S", "protected-pw")).withBroker(BrokerAddress("H", 1883));
}

NodeConfigRecord::Bytes olderRecord()
{
    NodeConfigRecord::Bytes bytes{'M', 'T', 'C', 1, 4, 0, 0, 0, 0x5b, 0x07, 0, 0};
    for (uint8_t channel = 1; channel <= 8; ++channel)
    {
        bytes.insert(bytes.end(), {
            channel, 0, 0, 0,       // ID
            0xff, 0xff, 0xff, 0xff, // unwired
            36, 0, 0, 0,            // feedback GPIO
            0, 0, 0, 0,             // address
            0, 0, 0, 0,             // settle
            0, 0, 0, 0,             // timeout
            0                       // orientation
        });
    }
    for (const std::string value : {"S", "protected-pw", "H"})
    {
        bytes.insert(bytes.end(), {static_cast<uint8_t>(value.size()), 0});
        bytes.insert(bytes.end(), value.begin(), value.end());
    }
    return bytes;
}

struct Inspection
{
    Inspection() { configFlash = {}; }
    NvsConfigStore store;

    void installOlderRecord()
    {
        configFlash.exists = true;
        configFlash.blobs["config"] = olderRecord();
    }
};
}

TEST_CASE_METHOD(Inspection, "Fresh NVS opens commissioning with the factory draft")
{
    const auto inspected = store.inspect();
    CHECK(inspected.state == ConfigurationState::Missing);
    CHECK_FALSE(inspected.active);
    CHECK_FALSE(inspected.olderDraft);
    CHECK(inspected.commissioningDraft() == NodeConfig::factoryDefault());
    CHECK(store.load() == NodeConfig::factoryDefault());
    CHECK_FALSE(configFlash.open);
}

TEST_CASE_METHOD(Inspection, "A valid current config takes precedence over the older copy")
{
    installOlderRecord();
    const auto current = olderConfig().withId(NodeId(6));
    REQUIRE(store.save(current));
    const auto inspected = store.inspect();
    CHECK(inspected.state == ConfigurationState::Current);
    CHECK(inspected.active == current);
    CHECK_FALSE(inspected.olderDraft);
    CHECK(store.load() == current);
    CHECK_FALSE(configFlash.open);
}

TEST_CASE_METHOD(Inspection, "An absent current record allows a valid older config to become active")
{
    installOlderRecord();
    const auto inspected = store.inspect();
    CHECK(inspected.state == ConfigurationState::Older);
    CHECK(inspected.active == olderConfig());
    CHECK_FALSE(inspected.olderDraft);
    CHECK(store.load() == olderConfig());
    CHECK_FALSE(configFlash.open);
}

TEST_CASE_METHOD(Inspection, "Corrupt current storage exposes the older config only as a review draft")
{
    installOlderRecord();
    SECTION("corrupt record bytes")
    {
        configFlash.blobs["config-v2"] = {'M', 'T', 'C', 2};
    }
    SECTION("current record key has an incompatible type")
    {
        configFlash.wrongType = "config-v2";
    }

    const auto inspected = store.inspect();
    CHECK(inspected.state == ConfigurationState::Corrupt);
    CHECK_FALSE(inspected.active);
    CHECK(inspected.olderDraft == olderConfig());
    CHECK(inspected.commissioningDraft() == olderConfig());
    CHECK(BootModeSelector::select(inspected, false) == BootMode::NeedsCommissioning);
    CHECK_FALSE(store.load());
    CHECK_FALSE(configFlash.open);

    CommissioningSession draft(store, inspected.commissioningDraft());
    CHECK(draft.apply(ParsedCommand::show()).response.find("protected-pw") == std::string::npos);
    CHECK_FALSE(draft.savedWifiPassword());
}

TEST_CASE_METHOD(Inspection, "Flash I/O failure is distinct from corrupt configuration bytes")
{
    SECTION("cannot open configuration")
    {
        configFlash.failOpen = true;
    }
    SECTION("cannot read the current blob")
    {
        installOlderRecord();
        configFlash.failRead = "config-v2";
    }

    const auto inspected = store.inspect();
    CHECK(inspected.state == ConfigurationState::ReadError);
    CHECK_FALSE(inspected.active);
    CHECK_FALSE(store.load());
    CHECK_FALSE(configFlash.open);
}
#endif
