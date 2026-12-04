#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

// Stand-in for only the flash calls the ESP32 boot request adapter uses.
using nvs_handle_t = int;
enum { NVS_READWRITE, ESP_OK, ESP_ERR_NVS_NOT_FOUND, ESP_FAIL };

struct FakeNvs
{
    enum class Failure { None, Open, Read, Write, Erase, Commit, Count };

    Failure failure = Failure::None;
    std::optional<uint8_t> value;
    std::optional<uint8_t> staged;
    bool wrongType = false;
    bool open = false;
};

inline FakeNvs nvs;

inline int nvs_open(const char*, int, nvs_handle_t* handle)
{
    if (nvs.failure == FakeNvs::Failure::Open)
    {
        return ESP_FAIL;
    }
    *handle = 1;
    nvs.open = true;
    nvs.staged = nvs.value;
    return ESP_OK;
}

inline void nvs_close(nvs_handle_t)
{
    nvs.open = false;
}

inline int nvs_get_u8(nvs_handle_t, const char*, uint8_t* value)
{
    if (nvs.failure == FakeNvs::Failure::Read)
    {
        return ESP_FAIL;
    }
    if (nvs.wrongType || !nvs.value)
    {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    *value = *nvs.value;
    return ESP_OK;
}

inline int nvs_get_used_entry_count(nvs_handle_t, std::size_t* count)
{
    if (nvs.failure == FakeNvs::Failure::Count)
    {
        return ESP_FAIL;
    }
    *count = nvs.wrongType || nvs.value ? 1 : 0;
    return ESP_OK;
}

inline int nvs_set_u8(nvs_handle_t, const char*, uint8_t value)
{
    if (nvs.failure == FakeNvs::Failure::Write)
    {
        return ESP_FAIL;
    }
    nvs.staged = value;
    return ESP_OK;
}

inline int nvs_erase_key(nvs_handle_t, const char*)
{
    if (nvs.failure == FakeNvs::Failure::Erase)
    {
        return ESP_FAIL;
    }
    nvs.staged.reset();
    return ESP_OK;
}

inline int nvs_commit(nvs_handle_t)
{
    if (nvs.failure == FakeNvs::Failure::Commit)
    {
        return ESP_FAIL;
    }
    nvs.value = nvs.staged;
    return ESP_OK;
}
