#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "domain/DirectionSnapshot.h"

class DirectionSnapshotRecord
{
    static constexpr std::array<uint8_t, 4> kHeader{'M', 'T', 'D', 1};
    static constexpr uint8_t kUnwiredPinByte = 0xff;
    static constexpr std::size_t kChecksumOffset = kHeader.size() + 1 + 4 * DirectionSnapshot::kChannelCount + 2;
    static constexpr std::size_t kChecksumBytes = 4;

public:
    using Bytes = std::array<uint8_t, kChecksumOffset + kChecksumBytes>;

    static std::optional<Bytes> encode(const DirectionSnapshot& snapshot)
    {
        if (!valid(snapshot))
        {
            return std::nullopt;
        }
        Bytes bytes{};
        std::copy(kHeader.begin(), kHeader.end(), bytes.begin());
        std::size_t offset = kHeader.size();
        bytes[offset++] = static_cast<uint8_t>(snapshot.nodeId_);
        for (const auto& channel : snapshot.channels_)
        {
            bytes[offset++] = channel.pin == TurnoutPins::kUnwired ? kUnwiredPinByte : static_cast<uint8_t>(channel.pin);
            bytes[offset++] = static_cast<uint8_t>(channel.address);
            bytes[offset++] = static_cast<uint8_t>(channel.address >> 8);
            bytes[offset++] = channel.inverted ? 1 : 0;
        }
        bytes[offset++] = snapshot.known_;
        bytes[offset++] = snapshot.thrown_;

        const uint32_t checksum = crc32(bytes);
        for (std::size_t byte = 0; byte < kChecksumBytes; ++byte)
        {
            bytes[offset++] = static_cast<uint8_t>(checksum >> (8 * byte));
        }
        return bytes;
    }

    static std::optional<DirectionSnapshot> decode(const Bytes& bytes)
    {
        if (!std::equal(kHeader.begin(), kHeader.end(), bytes.begin()))
        {
            return std::nullopt;
        }
        uint32_t checksum = 0;
        for (std::size_t byte = 0; byte < kChecksumBytes; ++byte)
        {
            checksum |= static_cast<uint32_t>(bytes[kChecksumOffset + byte]) << (8 * byte);
        }
        if (checksum != crc32(bytes))
        {
            return std::nullopt;
        }

        std::size_t offset = kHeader.size();
        DirectionSnapshot snapshot(bytes[offset++]);
        for (auto& channel : snapshot.channels_)
        {
            const auto pin = bytes[offset++];
            channel.pin = pin == kUnwiredPinByte ? TurnoutPins::kUnwired : pin;
            const auto lowAddress = bytes[offset++];
            const auto highAddress = bytes[offset++];
            channel.address = lowAddress | (highAddress << 8);
            const auto inverted = bytes[offset++];
            if (inverted > 1)
            {
                return std::nullopt;
            }
            channel.inverted = inverted != 0;
        }
        snapshot.known_ = bytes[offset++];
        snapshot.thrown_ = bytes[offset];
        return valid(snapshot) ? std::optional<DirectionSnapshot>(snapshot) : std::nullopt;
    }

private:
    static bool valid(const DirectionSnapshot& snapshot)
    {
        if (snapshot.nodeId_ < 1 || snapshot.nodeId_ > 16
            || (snapshot.known_ & ~snapshot.wiredChannels()) != 0
            || (snapshot.thrown_ & ~snapshot.known_) != 0)
        {
            return false;
        }
        for (const auto& channel : snapshot.channels_)
        {
            if (channel.pin == TurnoutPins::kUnwired)
            {
                if (channel.address != 0 || channel.inverted)
                {
                    return false;
                }
            }
            else if (std::find(TurnoutPins::kOutput.begin(), TurnoutPins::kOutput.end(), channel.pin)
                    == TurnoutPins::kOutput.end()
                || channel.address < 0 || channel.address > NodeConfig::kMaxLocoNetAddress)
            {
                return false;
            }
        }
        return true;
    }

    static uint32_t crc32(const Bytes& bytes)
    {
        uint32_t crc = 0xffffffffu;
        for (std::size_t offset = 0; offset < kChecksumOffset; ++offset)
        {
            crc ^= bytes[offset];
            for (int bit = 0; bit < 8; ++bit)
            {
                crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
            }
        }
        return ~crc;
    }
};
