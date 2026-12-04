#pragma once

class TurnoutId
{
public:
    explicit TurnoutId(int value) : value_(value)
    {
    }

    static TurnoutId forNode(int node, int channel)
    {
        return TurnoutId(node * 100 + channel);
    }

    int node() const { return value_ / 100; }
    int channel() const { return value_ % 100; }

    int value() const
    {
        return value_;
    }

    bool operator==(const TurnoutId& other) const
    {
        return value_ == other.value_;
    }

    bool operator!=(const TurnoutId& other) const
    {
        return !(*this == other);
    }

private:
    int value_;
};
