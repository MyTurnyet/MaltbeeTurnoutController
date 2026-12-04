#pragma once

#ifdef ARDUINO

#include <cstddef>
#include <cstdint>

#include <nvs.h>

#include "ports/SetupModeRequestStore.h"

// Separate NVS namespace from NvsConfigStore's "mcs-cfg" - this is a
// transient boot-intent flag, not part of the node's actual configuration.
class NvsSetupModeRequestStore : public SetupModeRequestStore
{
public:
    bool requestOnNextBoot() override
    {
        nvs_handle_t handle;
        if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK)
        {
            return false;
        }
        // Preferences::putBool stored uint8 values under this same key.
        const bool saved = nvs_set_u8(handle, kKey, 1) == ESP_OK && nvs_commit(handle) == ESP_OK;
        nvs_close(handle);
        return saved;
    }

    SetupModeRequest consumeRequest() override
    {
        nvs_handle_t handle;
        if (nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK)
        {
            return SetupModeRequest::StorageError;
        }
        const auto request = clearPendingRequest(handle);
        nvs_close(handle);
        return request;
    }

private:
    static SetupModeRequest clearPendingRequest(nvs_handle_t handle)
    {
        uint8_t pending = 0;
        const auto read = nvs_get_u8(handle, kKey, &pending);
        if (read == ESP_ERR_NVS_NOT_FOUND)
        {
            // This namespace stores only the request flag. IDF 4.4 can also
            // report NOT_FOUND for a key written with a different value type.
            std::size_t entries = 0;
            if (nvs_get_used_entry_count(handle, &entries) != ESP_OK || entries != 0)
            {
                return SetupModeRequest::StorageError;
            }
            return SetupModeRequest::None;
        }
        if (read == ESP_OK && pending == 0)
        {
            return SetupModeRequest::None;
        }
        if (read != ESP_OK || pending != 1)
        {
            return SetupModeRequest::StorageError;
        }
        const bool cleared = nvs_erase_key(handle, kKey) == ESP_OK && nvs_commit(handle) == ESP_OK;
        return cleared ? SetupModeRequest::Requested : SetupModeRequest::StorageError;
    }

    static constexpr const char* kNamespace = "mcs-boot";
    static constexpr const char* kKey = "wsetup";
};

#endif
