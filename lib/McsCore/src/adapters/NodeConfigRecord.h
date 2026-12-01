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
    // Version 1 stores the header, node ID, broker port, eight turnout records,
    // then SSID, password, and broker host. Integers use little endian. Each
    // turnout has six 32-bit fields and a one-byte orientation. Strings have
    // 16-bit byte lengths and carry no terminators.
    static constexpr std::array<uint8_t, 4> kHeader{'M', 'T', 'C', 1};
    static constexpr std::size_t kTurnoutCount = 8;
    static constexpr std::size_t kStringCount = 3;
    static constexpr std::size_t kWordBytes = 4;
    static constexpr std::size_t kLengthBytes = 2;
    static_assert(std::numeric_limits<int>::digits == 31, "NodeConfig uses 32-bit signed fields");

public:
    using Bytes = std::vector<uint8_t>;
    // Match the largest string previously representable by Preferences/NVS.
    static constexpr std::size_t kMaxStringBytes = 3999;
    static constexpr std::size_t kMinEncodedBytes = kHeader.size() + 2 * kWordBytes
        + kTurnoutCount * (6 * kWordBytes + 1) + kStringCount * kLengthBytes;
    static constexpr std::size_t kMaxEncodedBytes = kMinEncodedBytes + kStringCount * kMaxStringBytes;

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
        encoded.insert(encoded.end(), kHeader.begin(), kHeader.end());
        appendUnsigned(encoded, static_cast<uint32_t>(config.id().value()), kWordBytes);
        appendUnsigned(encoded, static_cast<uint32_t>(config.broker().port()), kWordBytes);

        for (std::size_t index = 0; index < kTurnoutCount; ++index)
        {
            const auto& turnout = config.turnouts()[index];
            appendUnsigned(encoded, static_cast<uint32_t>(turnout.id().value()), kWordBytes);
            appendUnsigned(encoded, static_cast<uint32_t>(turnout.outputPin()), kWordBytes);
            appendUnsigned(encoded, static_cast<uint32_t>(turnout.feedbackPin()), kWordBytes);
            appendUnsigned(encoded, static_cast<uint32_t>(config.locoNetAddresses()[index]), kWordBytes);
            appendUnsigned(encoded, turnout.settleDuration().milliseconds(), kWordBytes);
            appendUnsigned(encoded, turnout.movementTimeout().milliseconds(), kWordBytes);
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
        if (encoded.size() < kMinEncodedBytes || encoded.size() > kMaxEncodedBytes
            || !std::equal(kHeader.begin(), kHeader.end(), encoded.begin()))
        {
            return std::nullopt;
        }

        std::size_t offset = kHeader.size();
        const NodeId nodeId(readSigned(encoded, offset));
        const int brokerPort = readSigned(encoded, offset);
        std::array<TurnoutConfig, kTurnoutCount> turnouts = NodeConfig::factoryDefault().turnouts();
        std::array<int, kTurnoutCount> addresses{};
        for (std::size_t index = 0; index < kTurnoutCount; ++index)
        {
            const TurnoutId id(readSigned(encoded, offset));
            const int outputPin = readSigned(encoded, offset);
            const int feedbackPin = readSigned(encoded, offset);
            addresses[index] = readSigned(encoded, offset);
            const Duration settle(readUnsigned(encoded, offset, kWordBytes));
            const Duration timeout(readUnsigned(encoded, offset, kWordBytes));
            const uint8_t inverted = encoded[offset++];
            if (inverted > 1)
            {
                return std::nullopt;
            }
            turnouts[index] = TurnoutConfig(id, outputPin, feedbackPin,
                inverted ? Orientation::inverted() : Orientation::normal(), settle, timeout);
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

private:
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
