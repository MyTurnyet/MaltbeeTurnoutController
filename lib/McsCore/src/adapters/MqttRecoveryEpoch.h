#pragma once

#include <cstdint>
#include <optional>

class MqttRecoveryEpoch
{
public:
    struct Observation
    {
        bool discardPending;
        bool canStageDirections;
    };

    template <typename Link>
    Observation observe(const Link& link, bool connected)
    {
        const auto next = connected ? current(link, 0) : std::nullopt;
        const bool discard = !connected || next != previous_;
        previous_ = next;
        return {discard, next.has_value()};
    }

    template <typename Link>
    static bool supported(const Link& link)
    {
        return current(link, 0).has_value();
    }

private:
    template <typename Link>
    static auto current(const Link& link, int) -> decltype(std::optional<uint32_t>{link.connectionEpoch()})
    {
        return link.connectionEpoch();
    }

    template <typename Link>
    static std::optional<uint32_t> current(const Link&, long)
    {
        // Older clients reconnect internally without exposing that transition.
        return std::nullopt;
    }

    std::optional<uint32_t> previous_;
};
