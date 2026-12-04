#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "support/FakeDeviceIdentity.h"
#include "support/FakeSetupModeRequestStore.h"

TEST_CASE("FakeDeviceIdentity reports the configured MAC")
{
    MacAddress mac({0x24, 0x6F, 0x28, 0xAB, 0x3F, 0x2A});
    FakeDeviceIdentity identity(mac);
    REQUIRE(identity.mac() == mac);
}

TEST_CASE("FakeSetupModeRequestStore has no pending request by default")
{
    FakeSetupModeRequestStore store;
    REQUIRE(store.consumeRequest() == SetupModeRequest::None);
}

TEST_CASE("FakeSetupModeRequestStore reports and clears a pending request")
{
    FakeSetupModeRequestStore store;
    REQUIRE(store.requestOnNextBoot());

    REQUIRE(store.consumeRequest() == SetupModeRequest::Requested);
    REQUIRE(store.consumeRequest() == SetupModeRequest::None);
}
