#pragma once

#include <array>
#include <cstddef>
#include <string>

#include "domain/PayloadCodec.h"
#include "domain/TurnoutId.h"
#include "ports/MqttTransport.h"

class Loco2MqttCommandReceipt
{
public:
    Loco2MqttCommandReceipt(MqttTransport& transport, int nodeId, std::array<int, 8> addresses)
        : transport_(transport), nodeId_(nodeId), addresses_(addresses),
          topicPrefix_("mtc/" + std::to_string(nodeId) + "/turnout/")
    {
    }

    void record(TurnoutId id, TurnoutPosition direction)
    {
        const int channel = id.channel();
        if (id.node() != nodeId_ || channel < 1 || channel > static_cast<int>(addresses_.size())
            || pendingCount_ == pending_.size())
        {
            return;
        }

        const int address = addresses_[channel - 1];
        if (address != 0)
        {
            pending_[pendingCount_++] = {address, direction};
        }
    }

    void flush(bool connected)
    {
        if (connected)
        {
            for (std::size_t i = 0; i < pendingCount_; ++i)
            {
                const auto& receipt = pending_[i];
                transport_.publish(topicPrefix_ + std::to_string(receipt.address) + "/received",
                    PayloadCodec::encode(receipt.direction), false);
            }
        }
        pendingCount_ = 0;
    }

private:
    struct Receipt
    {
        int address = 0;
        TurnoutPosition direction = TurnoutPosition::closed();
    };

    MqttTransport& transport_;
    const int nodeId_;
    const std::array<int, 8> addresses_;
    const std::string topicPrefix_;
    std::array<Receipt, 16> pending_{};
    std::size_t pendingCount_ = 0;
};
