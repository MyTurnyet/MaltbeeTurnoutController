#pragma once

#ifdef ARDUINO

#include <nvs.h>

#include "adapters/DirectionSnapshotRecord.h"
#include "ports/DirectionStore.h"

class NvsDirectionStore final : public DirectionStore
{
public:
    DirectionLoadResult load() override
    {
        nvs_handle_t handle;
        const auto status = nvs_open(kNamespace, NVS_READONLY, &handle);
        if (status == ESP_ERR_NVS_NOT_FOUND)
        {
            return {DirectionLoadStatus::Missing, std::nullopt};
        }
        if (status != ESP_OK)
        {
            return {DirectionLoadStatus::ReadError, std::nullopt};
        }

        DirectionSnapshotRecord::Bytes bytes{};
        std::size_t length = bytes.size();
        const auto read = nvs_get_blob(handle, kKey, bytes.data(), &length);
        if (read == ESP_ERR_NVS_NOT_FOUND)
        {
            // IDF 4.4 can return NOT_FOUND for a key with the wrong type.
            // This namespace contains only our record, so any entry means
            // there is data present that cannot be read as its blob.
            std::size_t entries = 0;
            const auto count = nvs_get_used_entry_count(handle, &entries);
            nvs_close(handle);
            if (count != ESP_OK)
            {
                return {DirectionLoadStatus::ReadError, std::nullopt};
            }
            return {entries == 0 ? DirectionLoadStatus::Missing : DirectionLoadStatus::Corrupt, std::nullopt};
        }
        nvs_close(handle);
        if (read == ESP_ERR_NVS_INVALID_LENGTH || read == ESP_ERR_NVS_TYPE_MISMATCH
            || (read == ESP_OK && length != bytes.size()))
        {
            return {DirectionLoadStatus::Corrupt, std::nullopt};
        }
        if (read != ESP_OK)
        {
            return {DirectionLoadStatus::ReadError, std::nullopt};
        }
        const auto snapshot = DirectionSnapshotRecord::decode(bytes);
        return {snapshot ? DirectionLoadStatus::Loaded : DirectionLoadStatus::Corrupt, snapshot};
    }

    DirectionWriteResult save(const DirectionSnapshot& snapshot) override
    {
        const auto bytes = DirectionSnapshotRecord::encode(snapshot);
        nvs_handle_t handle;
        if (!bytes || nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK)
        {
            return DirectionWriteResult::Unchanged;
        }
        const auto written = nvs_set_blob(handle, kKey, bytes->data(), bytes->size());
        const auto committed = written == ESP_OK ? nvs_commit(handle) : written;
        nvs_close(handle);

        // IDF can finish certain failed writes on its next initialization.
        // A read that still returns the old value cannot prove such a failure
        // left the old value authoritative.
        if (written == ESP_ERR_NVS_NOT_ENOUGH_SPACE)
        {
            return DirectionWriteResult::Unchanged;
        }
        if (committed != ESP_OK)
        {
            return DirectionWriteResult::Indeterminate;
        }

        const auto loaded = load();
        return loaded.status == DirectionLoadStatus::Loaded && loaded.snapshot && *loaded.snapshot == snapshot
            ? DirectionWriteResult::Committed
            : DirectionWriteResult::Indeterminate;
    }

private:
    static constexpr const char* kNamespace = "mcs-motion";
    static constexpr const char* kKey = "directions";
};

#endif
