#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "domain/NodeConfig.h"

class NodeConfigRecord
{
    // The header precedes the node ID, broker port, eight turnout records,
    // SSID, password, and broker host. Version 2 turnout records contain
    // ID, output pin, LocoNet address, and a one-byte orientation. Version 1
    // also stores a feedback pin before the address and two timings after it.
    // Integers use little endian. Strings have 16-bit lengths and no terminators.
    static constexpr std::array<uint8_t, 4> kHeaderV1{'M', 'T', 'C', 1};
    static constexpr std::array<uint8_t, 4> kHeaderV2{'M', 'T', 'C', 2};
    static constexpr std::size_t kTurnoutCount = 8;
    static constexpr std::size_t kStringCount = 3;
    static constexpr std::size_t kWordBytes = 4;
    static constexpr std::size_t kLengthBytes = 2;
    static_assert(std::numeric_limits<int>::digits == 31, "NodeConfig uses 32-bit signed fields");

public:
    using Bytes = std::vector<uint8_t>;
    // Match the largest string previously representable by Preferences/NVS.
    static constexpr std::size_t kMaxStringBytes = 3999;
    static constexpr std::size_t kMinEncodedBytes = kHeaderV2.size() + 2 * kWordBytes
        + kTurnoutCount * (3 * kWordBytes + 1) + kStringCount * kLengthBytes;
    static constexpr std::size_t kMaxEncodedBytes = kMinEncodedBytes + kStringCount * kMaxStringBytes;
    static constexpr std::size_t kMinV1EncodedBytes = kMinEncodedBytes + kTurnoutCount * 3 * kWordBytes;
    static constexpr std::size_t kMaxV1EncodedBytes = kMinV1EncodedBytes + kStringCount * kMaxStringBytes;

    static std::optional<Bytes> encode(const NodeConfig& config)
    {
        const auto& ssid = config.wifi().ssid();
        const auto& password = config.wifi().password();
        const auto& host = config.broker().host();
        if (ssid.size() > kMaxStringBytes || password.size() > kMaxStringBytes || host.size() > kMaxStringBytes)
        {
            return std::nullopt;
        }

        Bytes encoded;
        encoded.reserve(kMinEncodedBytes + ssid.size() + password.size() + host.size());
        encoded.insert(encoded.end(), kHeaderV2.begin(), kHeaderV2.end());
        appendUnsigned(encoded, static_cast<uint32_t>(config.id().value()), kWordBytes);
        appendUnsigned(encoded, static_cast<uint32_t>(config.broker().port()), kWordBytes);

        for (std::size_t index = 0; index < kTurnoutCount; ++index)
        {
            const auto& turnout = config.turnouts()[index];
            appendUnsigned(encoded, static_cast<uint32_t>(turnout.id().value()), kWordBytes);
            appendUnsigned(encoded, static_cast<uint32_t>(turnout.outputPin()), kWordBytes);
            appendUnsigned(encoded, static_cast<uint32_t>(config.locoNetAddresses()[index]), kWordBytes);
            encoded.push_back(turnout.orientation().isInverted() ? 1 : 0);
        }

        for (const std::string* value : {&ssid, &password, &host})
        {
            appendUnsigned(encoded, static_cast<uint32_t>(value->size()), kLengthBytes);
            encoded.insert(encoded.end(), value->begin(), value->end());
        }
        return encoded;
    }

    static std::optional<NodeConfig> decode(const Bytes& encoded)
    {
        return decodeVersion(encoded, false);
    }

    static std::optional<NodeConfig> decodeV1(const Bytes& encoded)
    {
        return decodeVersion(encoded, true);
    }

private:
    static std::optional<NodeConfig> decodeVersion(const Bytes& encoded, bool version1)
    {
        const auto& header = version1 ? kHeaderV1 : kHeaderV2;
        const auto minBytes = version1 ? kMinV1EncodedBytes : kMinEncodedBytes;
        const auto maxBytes = version1 ? kMaxV1EncodedBytes : kMaxEncodedBytes;
        if (encoded.size() < minBytes || encoded.size() > maxBytes
            || !std::equal(header.begin(), header.end(), encoded.begin()))
        {
            return std::nullopt;
        }

        std::size_t offset = header.size();
        const NodeId nodeId(readSigned(encoded, offset));
        const int brokerPort = readSigned(encoded, offset);
        std::array<TurnoutConfig, kTurnoutCount> turnouts = NodeConfig::factoryDefault().turnouts();
        std::array<int, kTurnoutCount> addresses{};
        for (std::size_t index = 0; index < kTurnoutCount; ++index)
        {
            const TurnoutId id(readSigned(encoded, offset));
            const int outputPin = readSigned(encoded, offset);
            if (version1)
            {
                offset += kWordBytes; // Feedback pin
            }
            addresses[index] = readSigned(encoded, offset);
            if (version1)
            {
                offset += 2 * kWordBytes; // Settle delay and movement timeout
            }
            const uint8_t inverted = encoded[offset++];
            if (inverted > 1)
            {
                return std::nullopt;
            }
            turnouts[index] = TurnoutConfig(id, outputPin,
                inverted ? Orientation::inverted() : Orientation::normal());
        }

        std::string ssid;
        std::string password;
        std::string host;
        if (!readString(encoded, offset, ssid) || !readString(encoded, offset, password)
            || !readString(encoded, offset, host) || offset != encoded.size())
        {
            return std::nullopt;
        }

        return NodeConfig(nodeId, WifiCredentials(std::move(ssid), std::move(password)),
            BrokerAddress(std::move(host), brokerPort), std::move(turnouts), addresses);
    }

    static void appendUnsigned(Bytes& encoded, uint32_t value, std::size_t width)
    {
        for (std::size_t byte = 0; byte < width; ++byte)
        {
            encoded.push_back(static_cast<uint8_t>(value >> (8 * byte)));
        }
    }

    static uint32_t readUnsigned(const Bytes& encoded, std::size_t& offset, std::size_t width)
    {
        uint32_t value = 0;
        for (std::size_t byte = 0; byte < width; ++byte)
        {
            value |= static_cast<uint32_t>(encoded[offset++]) << (8 * byte);
        }
        return value;
    }

    static int readSigned(const Bytes& encoded, std::size_t& offset)
    {
        const auto bits = readUnsigned(encoded, offset, kWordBytes);
        if (bits <= std::numeric_limits<int>::max())
        {
            return static_cast<int>(bits);
        }
        return -1 - static_cast<int>(std::numeric_limits<uint32_t>::max() - bits);
    }

    static bool readString(const Bytes& encoded, std::size_t& offset, std::string& value)
    {
        if (encoded.size() - offset < kLengthBytes)
        {
            return false;
        }
        const auto length = readUnsigned(encoded, offset, kLengthBytes);
        if (length > kMaxStringBytes || length > encoded.size() - offset)
        {
            return false;
        }
        value.assign(reinterpret_cast<const char*>(encoded.data() + offset), length);
        offset += length;
        return true;
    }
};
