#pragma once

#include <array>
#include <optional>

#include "adapters/Loco2MqttStateSource.h"
#include "domain/TurnoutId.h"
#include "domain/TurnoutPosition.h"
#include "ports/MqttTransport.h"
#include "ports/TurnoutCommandSink.h"

// Turns the states Loco2MQTT publishes for this board's LocoNet addresses
// into commands for the board's own turnouts after listen() registers them.
class Loco2MqttCommandSource
{
public:
    Loco2MqttCommandSource(MqttTransport& transport, TurnoutCommandSink& sink, int nodeId,
                           std::array<int, 8> locoNetAddresses)
        : transport_(transport), sink_(sink), nodeId_(nodeId), locoNetAddresses_(locoNetAddresses)
    {
    }

    void listen()
    {
        if (!states_.has_value())
        {
            states_.emplace(transport_, locoNetAddresses_);
        }
    }

    void poll()
    {
        Loco2MqttStateUpdate update{};
        while (states_.has_value() && states_->poll(update))
        {
            dispatch(update);
        }
    }

    void discardPending()
    {
        Loco2MqttStateUpdate update{};
        while (states_ && states_->poll(update))
        {
            // These updates belong to the previous connection.
        }
    }

private:
    void dispatch(const Loco2MqttStateUpdate& update)
    {
        sink_.command(TurnoutId::forNode(nodeId_, update.channel), positionFor(update.position));
    }

    TurnoutPosition positionFor(Loco2MqttPosition position) const
    {
        return position == Loco2MqttPosition::Closed ? TurnoutPosition::closed() : TurnoutPosition::thrown();
    }

    MqttTransport& transport_;
    TurnoutCommandSink& sink_;
    int nodeId_;
    std::array<int, 8> locoNetAddresses_;
    std::optional<Loco2MqttStateSource8> states_;
};
