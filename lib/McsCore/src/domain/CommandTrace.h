#pragma once

#include <array>
#include <cstddef>

enum class CommandTraceAction { Received, Blocked, Applied, StorageFailed, StorageUnverified };

struct CommandTraceEvent
{
    unsigned long milliseconds;
    CommandTraceAction action;
    int channel;
    int address;
    bool thrown;
    int pin = -1;
    int level = -1;
};

class CommandTrace
{
public:
    static constexpr std::size_t kCapacity = 16;

    void record(CommandTraceEvent event)
    {
        if (size_ == kCapacity)
        {
            next_ = (next_ + 1) % kCapacity;
            --size_;
            ++dropped_;
        }
        events_[(next_ + size_) % kCapacity] = event;
        ++size_;
    }

    const CommandTraceEvent* front() const
    {
        return size_ == 0 ? nullptr : &events_[next_];
    }

    void pop()
    {
        if (size_ != 0)
        {
            next_ = (next_ + 1) % kCapacity;
            --size_;
        }
    }

    unsigned long dropped() const { return dropped_; }

private:
    std::array<CommandTraceEvent, kCapacity> events_{};
    std::size_t next_ = 0;
    std::size_t size_ = 0;
    unsigned long dropped_ = 0;
};
