#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

using nvs_handle_t = int;
using esp_err_t = int;
enum { ESP_OK, ESP_FAIL, ESP_ERR_NVS_NOT_FOUND, ESP_ERR_NVS_TYPE_MISMATCH, NVS_READONLY, NVS_READWRITE, NVS_TYPE_ANY };
constexpr const char* NVS_DEFAULT_PART_NAME = "nvs";

struct ConfigFlash
{
    std::map<std::string, std::vector<uint8_t>> blobs;
    std::string wrongType;
    std::string failRead;
    bool exists = false;
    bool failOpen = false;
    bool open = false;
};

inline ConfigFlash configFlash;

inline esp_err_t nvs_open(const char*, int mode, nvs_handle_t* handle)
{
    if (configFlash.failOpen)
    {
        return ESP_FAIL;
    }
    if (!configFlash.exists && mode == NVS_READONLY)
    {
        return ESP_ERR_NVS_NOT_FOUND;
    }
    *handle = 1;
    configFlash.exists = true;
    configFlash.open = true;
    return ESP_OK;
}

inline void nvs_close(nvs_handle_t) { configFlash.open = false; }

inline esp_err_t nvs_get_blob(nvs_handle_t, const char* key, void* output, std::size_t* length)
{
    if (configFlash.failRead == key)
    {
        return ESP_FAIL;
    }
    const auto found = configFlash.blobs.find(key);
    if (found == configFlash.blobs.end())
    {
        // The real ESP-IDF getter also reports NOT_FOUND for some wrong types.
        return ESP_ERR_NVS_NOT_FOUND;
    }
    const auto& bytes = found->second;
    if (output && *length < bytes.size())
    {
        return ESP_FAIL;
    }
    if (output)
    {
        std::copy(bytes.begin(), bytes.end(), static_cast<uint8_t*>(output));
    }
    *length = bytes.size();
    return ESP_OK;
}

inline esp_err_t nvs_set_blob(nvs_handle_t, const char* key, const void* input, std::size_t length)
{
    const auto* bytes = static_cast<const uint8_t*>(input);
    configFlash.blobs[key].assign(bytes, bytes + length);
    return ESP_OK;
}

inline esp_err_t nvs_commit(nvs_handle_t) { return ESP_OK; }
inline esp_err_t nvs_get_i32(nvs_handle_t, const char*, int32_t*) { return ESP_ERR_NVS_NOT_FOUND; }
inline esp_err_t nvs_get_u8(nvs_handle_t, const char*, uint8_t*) { return ESP_ERR_NVS_NOT_FOUND; }
inline esp_err_t nvs_get_str(nvs_handle_t, const char*, char*, std::size_t*) { return ESP_ERR_NVS_NOT_FOUND; }

struct ConfigEntryIterator
{
    std::vector<std::string> keys;
    std::size_t index = 0;
};

using nvs_iterator_t = ConfigEntryIterator*;
struct nvs_entry_info_t { const char* key = nullptr; };

inline nvs_iterator_t nvs_entry_find(const char*, const char*, int)
{
    auto* iterator = new ConfigEntryIterator;
    for (const auto& entry : configFlash.blobs)
    {
        iterator->keys.push_back(entry.first);
    }
    if (!configFlash.wrongType.empty())
    {
        iterator->keys.push_back(configFlash.wrongType);
    }
    if (iterator->keys.empty())
    {
        delete iterator;
        return nullptr;
    }
    return iterator;
}

inline void nvs_entry_info(nvs_iterator_t iterator, nvs_entry_info_t* info)
{
    info->key = iterator->keys[iterator->index].c_str();
}

inline void nvs_release_iterator(nvs_iterator_t iterator) { delete iterator; }

inline nvs_iterator_t nvs_entry_next(nvs_iterator_t iterator)
{
    if (++iterator->index == iterator->keys.size())
    {
        nvs_release_iterator(iterator);
        return nullptr;
    }
    return iterator;
}

inline esp_err_t nvs_get_used_entry_count(nvs_handle_t, std::size_t* count)
{
    *count = configFlash.blobs.size() + (configFlash.wrongType.empty() ? 0 : 1);
    return ESP_OK;
}
