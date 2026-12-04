#pragma once

#include <cstddef>
#include <string>

#include "adapters/DirectionRecoveryCommands.h"
#include "ports/UartPort.h"
#include "domain/CommissioningSession.h"
#include "domain/CommandLineParser.h"
#include "domain/ParsedCommand.h"

class SerialCommissioningAdapter
{
public:
    SerialCommissioningAdapter(UartPort& uart, CommissioningSession& session, DirectionRecovery* recovery = nullptr)
        : uart_(uart), session_(session), recovery_(recovery)
    {
    }

    void poll()
    {
        for (std::size_t read = 0; read < kMaxBytesPerPoll && uart_.available(); ++read)
        {
            char c = uart_.read();

            if (c == '\n')
            {
                if (discardingLine_)
                {
                    uart_.write("ERROR: command line too long\n");
                    discardingLine_ = false;
                }
                else
                {
                    handleLine(buffer_);
                }
                buffer_.clear();

                if (rebootRequested_)
                {
                    return;
                }
            }
            else if (c != '\r' && !discardingLine_)
            {
                if (buffer_.size() == kMaxLineBytes)
                {
                    buffer_.clear();
                    discardingLine_ = true;
                }
                else
                {
                    buffer_.push_back(c);
                }
            }
        }
    }

    bool rebootRequested() const
    {
        return rebootRequested_;
    }

private:
    static constexpr std::size_t kMaxBytesPerPoll = 128;
    static constexpr std::size_t kMaxLineBytes = 512;

    void handleLine(const std::string& line)
    {
        if (line.empty())
        {
            return;
        }

        if (recovery_ != nullptr)
        {
            if (const auto response = DirectionRecoveryCommands::handle(*recovery_, line))
            {
                uart_.write(*response + "\n");
                return;
            }
        }

        ParsedCommand command = CommandLineParser::parse(line);
        CommissioningResult result = session_.apply(command);

        uart_.write(result.response + "\n");

        if (result.rebootRequested)
        {
            rebootRequested_ = true;
        }
    }

    UartPort& uart_;
    CommissioningSession& session_;
    DirectionRecovery* recovery_;
    std::string buffer_;
    bool discardingLine_ = false;
    bool rebootRequested_ = false;
};
