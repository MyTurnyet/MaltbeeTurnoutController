#pragma once

#ifdef ARDUINO

#include <nvs.h>

#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <utility>

#include "adapters/NodeConfigRecord.h"
#include "domain/StoredConfiguration.h"
#include "ports/ConfigStore.h"

class NvsConfigStore : public ConfigStore
{
public:
    bool save(const NodeConfig& config) override
    {
        const auto encoded = NodeConfigRecord::encode(config);
        nvs_handle_t handle;
        if (!encoded || nvs_open(kNamespace, NVS_READWRITE, &handle) != ESP_OK)
        {
            return false;
        }

        const bool saved = nvs_set_blob(handle, kRecordKey, encoded->data(), encoded->size()) == ESP_OK
            && nvs_commit(handle) == ESP_OK;
        nvs_close(handle);
        return saved;
    }

    std::optional<NodeConfig> load() override
    {
        const auto stored = inspect();
        if (stored.state == ConfigurationState::Missing)
        {
            return NodeConfig::factoryDefault();
        }
        return stored.active;
    }

    StoredConfiguration inspect() const
    {
        nvs_handle_t handle;
        const auto status = nvs_open(kNamespace, NVS_READONLY, &handle);
        if (status == ESP_ERR_NVS_NOT_FOUND)
        {
            return {ConfigurationState::Missing, std::nullopt, std::nullopt};
        }
        if (status != ESP_OK)
        {
            return {ConfigurationState::ReadError, std::nullopt, std::nullopt};
        }
        auto config = inspectOpenedNamespace(handle);
        nvs_close(handle);
        return config;
    }

private:
    static constexpr const char* kNamespace = "mcs-cfg";
    // Saving to a new key preserves the version 1 record for older firmware.
    static constexpr const char* kRecordKey = "config-v2";
    static constexpr const char* kV1RecordKey = "config";

    static StoredConfiguration inspectOpenedNamespace(nvs_handle_t handle)
    {
        auto latest = readRecord(handle, kRecordKey, false);
        if (latest.active)
        {
            return latest;
        }

        auto older = readRecord(handle, kV1RecordKey, true);
        if (!older.active)
        {
            const auto legacy = loadLegacy(handle);
            if (legacy && *legacy != NodeConfig::factoryDefault())
            {
                if (older.state == ConfigurationState::Missing)
                {
                    older = {ConfigurationState::Older, legacy, std::nullopt};
                }
                else
                {
                    older.olderDraft = legacy;
                }
            }
            else if (!legacy && older.state == ConfigurationState::Missing)
            {
                older.state = ConfigurationState::ReadError;
            }
        }

        if (latest.state == ConfigurationState::Missing)
        {
            return older;
        }
        latest.olderDraft = older.active ? older.active : older.olderDraft;
        return latest;
    }

    static StoredConfiguration readRecord(nvs_handle_t handle, const char* key, bool version1)
    {
        std::size_t length = 0;
        const auto status = nvs_get_blob(handle, key, nullptr, &length);
        if (keyIsMissing(handle, status, key))
        {
            return {ConfigurationState::Missing, std::nullopt, std::nullopt};
        }
        if (status == ESP_ERR_NVS_NOT_FOUND || status == ESP_ERR_NVS_TYPE_MISMATCH)
        {
            return {ConfigurationState::Corrupt, std::nullopt, std::nullopt};
        }
        if (status != ESP_OK)
        {
            return {ConfigurationState::ReadError, std::nullopt, std::nullopt};
        }
        const auto minBytes = version1 ? NodeConfigRecord::kMinV1EncodedBytes : NodeConfigRecord::kMinEncodedBytes;
        const auto maxBytes = version1 ? NodeConfigRecord::kMaxV1EncodedBytes : NodeConfigRecord::kMaxEncodedBytes;
        if (length < minBytes || length > maxBytes)
        {
            return {ConfigurationState::Corrupt, std::nullopt, std::nullopt};
        }
        NodeConfigRecord::Bytes bytes(length);
        if (nvs_get_blob(handle, key, bytes.data(), &length) != ESP_OK || length != bytes.size())
        {
            return {ConfigurationState::ReadError, std::nullopt, std::nullopt};
        }
        auto decoded = version1 ? NodeConfigRecord::decodeV1(bytes) : NodeConfigRecord::decode(bytes);
        auto state = version1 ? ConfigurationState::Older : ConfigurationState::Current;
        return {decoded ? state : ConfigurationState::Corrupt, std::move(decoded), std::nullopt};
    }

    static bool keyIsMissing(nvs_handle_t handle, esp_err_t status, const char* key)
    {
        if (status != ESP_ERR_NVS_NOT_FOUND)
        {
            return false;
        }

        // ESP-IDF 4.4's typed reads can report NOT_FOUND for a different type.
        // Ensure a same-name entry does not silently trigger a legacy/default read.
        auto iterator = nvs_entry_find(NVS_DEFAULT_PART_NAME, kNamespace, NVS_TYPE_ANY);
        if (iterator == nullptr)
        {
            // A null iterator also signals allocation failure. Verify the namespace is empty.
            std::size_t usedEntries = 0;
            return nvs_get_used_entry_count(handle, &usedEntries) == ESP_OK && usedEntries == 0;
        }
        while (iterator != nullptr)
        {
            nvs_entry_info_t entry;
            nvs_entry_info(iterator, &entry);
            if (std::strcmp(entry.key, key) == 0)
            {
                nvs_release_iterator(iterator);
                return false;
            }
            iterator = nvs_entry_next(iterator);
        }
        return true;
    }

    template <typename Value>
    static bool readLegacyValue(nvs_handle_t handle, const char* key, Value& value,
        esp_err_t (*get)(nvs_handle_t, const char*, Value*))
    {
        const auto status = get(handle, key, &value);
        return status == ESP_OK || keyIsMissing(handle, status, key);
    }

    static bool readLegacyString(nvs_handle_t handle, const char* key, std::string& value)
    {
        std::size_t length = 0;
        const auto status = nvs_get_str(handle, key, nullptr, &length);
        if (keyIsMissing(handle, status, key))
        {
            return true;
        }
        if (status != ESP_OK || length == 0 || length > NodeConfigRecord::kMaxStringBytes + 1)
        {
            return false;
        }
        std::string buffer(length, '\0');
        if (nvs_get_str(handle, key, buffer.data(), &length) != ESP_OK || length != buffer.size()
            || buffer.back() != '\0')
        {
            return false;
        }
        buffer.pop_back();
        value = std::move(buffer);
        return true;
    }

    static std::optional<NodeConfig> loadLegacy(nvs_handle_t handle)
    {
        NodeConfig config = NodeConfig::factoryDefault();
        int32_t nodeId = config.id().value();
        int32_t brokerPort = config.broker().port();
        std::string ssid = config.wifi().ssid();
        std::string password = config.wifi().password();
        std::string host = config.broker().host();
        if (!readLegacyValue(handle, "id", nodeId, nvs_get_i32)
            || !readLegacyString(handle, "wssid", ssid)
            || !readLegacyString(handle, "wpass", password)
            || !readLegacyString(handle, "bhost", host)
            || !readLegacyValue(handle, "bport", brokerPort, nvs_get_i32))
        {
            return std::nullopt;
        }
        config = config.withId(NodeId(nodeId))
            .withWifi(WifiCredentials(std::move(ssid), std::move(password)))
            .withBroker(BrokerAddress(std::move(host), brokerPort));

        for (std::size_t index = 0; index < config.turnouts().size(); ++index)
        {
            if (!readLegacyTurnout(handle, static_cast<int>(index), config))
            {
                return std::nullopt;
            }
        }
        return config;
    }

    static bool readLegacyTurnout(nvs_handle_t handle, int index, NodeConfig& config)
    {
        const TurnoutConfig& fallback = config.turnouts()[index];
        int32_t outputPin = fallback.outputPin();
        int32_t address = config.locoNetAddresses()[index];
        uint8_t inverted = fallback.orientation().isInverted() ? 1 : 0;
        const std::string prefix = "t" + std::to_string(index);
        if (!readLegacyValue(handle, (prefix + "op").c_str(), outputPin, nvs_get_i32)
            || !readLegacyValue(handle, (prefix + "ad").c_str(), address, nvs_get_i32)
            || !readLegacyValue(handle, (prefix + "iv").c_str(), inverted, nvs_get_u8)
            || inverted > 1)
        {
            return false;
        }
        config = config.withTurnout(index, TurnoutConfig(fallback.id(), outputPin,
            inverted == 1 ? Orientation::inverted() : Orientation::normal()))
            .withLocoNetAddress(index, address);
        return true;
    }
};

#endif
