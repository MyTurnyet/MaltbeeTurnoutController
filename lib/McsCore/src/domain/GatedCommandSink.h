#pragma once

#include <functional>
#include <utility>

#include "domain/TurnoutId.h"
#include "domain/TurnoutPosition.h"
#include "ports/CommandGate.h"
#include "ports/TurnoutCommandSink.h"

// Passes commands on only while the gate is open; otherwise drops them.
class GatedCommandSink : public TurnoutCommandSink
{
public:
    using Observer = std::function<void(TurnoutId, TurnoutPosition, bool)>;

    GatedCommandSink(TurnoutCommandSink& inner, const CommandGate& gate, Observer observer = {})
        : inner_(inner), gate_(gate), observer_(std::move(observer))
    {
    }

    void command(TurnoutId id, TurnoutPosition position) override
    {
        const bool open = gate_.open();
        if (observer_)
        {
            observer_(id, position, open);
        }
        if (open)
        {
            inner_.command(id, position);
        }
    }

private:
    TurnoutCommandSink& inner_;
    const CommandGate& gate_;
    Observer observer_;
};
