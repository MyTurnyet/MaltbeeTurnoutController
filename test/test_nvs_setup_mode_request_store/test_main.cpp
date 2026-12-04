#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

// Compile the real ESP32 adapter against this suite's local nvs.h.
#ifndef ARDUINO
#define ARDUINO
#include "adapters/NvsSetupModeRequestStore.h"
#undef ARDUINO

namespace
{
struct Requests
{
    Requests() { nvs = FakeNvs{}; }
    NvsSetupModeRequestStore store;
};
}

TEST_CASE_METHOD(Requests, "The flash request is consumed only once")
{
    REQUIRE(store.consumeRequest() == SetupModeRequest::None);
    REQUIRE(store.requestOnNextBoot());
    REQUIRE(store.consumeRequest() == SetupModeRequest::Requested);
    REQUIRE(store.consumeRequest() == SetupModeRequest::None);
    REQUIRE_FALSE(nvs.open);
}

TEST_CASE_METHOD(Requests, "A setup request is rejected unless the write commits")
{
    for (auto failure : {FakeNvs::Failure::Open, FakeNvs::Failure::Write, FakeNvs::Failure::Commit})
    {
        nvs.failure = failure;
        REQUIRE_FALSE(store.requestOnNextBoot());
        REQUIRE_FALSE(nvs.value);
        REQUIRE_FALSE(nvs.open);
    }
    nvs.failure = FakeNvs::Failure::None;
    REQUIRE(store.requestOnNextBoot());
}

TEST_CASE_METHOD(Requests, "An unreadable or uncleared flag cannot request wireless setup")
{
    REQUIRE(store.requestOnNextBoot());
    for (auto failure : {FakeNvs::Failure::Open, FakeNvs::Failure::Read,
        FakeNvs::Failure::Erase, FakeNvs::Failure::Commit})
    {
        nvs.failure = failure;
        REQUIRE(store.consumeRequest() == SetupModeRequest::StorageError);
        REQUIRE(nvs.value == 1);
        REQUIRE_FALSE(nvs.open);
    }
    nvs.failure = FakeNvs::Failure::None;
    REQUIRE(store.consumeRequest() == SetupModeRequest::Requested);
    REQUIRE(store.consumeRequest() == SetupModeRequest::None);
}

TEST_CASE_METHOD(Requests, "A missing flag is distinguishable from corrupted storage")
{
    nvs.failure = FakeNvs::Failure::Count;
    REQUIRE(store.consumeRequest() == SetupModeRequest::StorageError);
    nvs.failure = FakeNvs::Failure::None;
    nvs.wrongType = true;
    REQUIRE(store.consumeRequest() == SetupModeRequest::StorageError);
    nvs.wrongType = false;
    nvs.value = 2;
    REQUIRE(store.consumeRequest() == SetupModeRequest::StorageError);
    nvs.value = 0;
    REQUIRE(store.consumeRequest() == SetupModeRequest::None);
}
#endif
