#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include "adapters/SerialCommissioningAdapter.h"
#include "domain/CommissioningSession.h"
#include "domain/NodeId.h"
#include "ports/DirectionRecovery.h"
#include "support/FakeUartPort.h"
#include "support/FakeConfigStore.h"

namespace
{
class RecordingRecovery : public DirectionRecovery
{
public:
    std::string status() override { return "Waiting for turnout 4"; }
    std::string reset() override { return "Recovery reset"; }
    std::string stage(int channel, TurnoutPosition direction) override
    {
        return std::to_string(channel) + (direction == TurnoutPosition::closed() ? " closed" : " thrown");
    }
};
}

TEST_CASE("dispatches a complete line and writes the response")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed("id 5\n");
    adapter.poll();

    REQUIRE(uart.written() == "OK\n");
    REQUIRE(session.draft().id() == NodeId(5));
}

TEST_CASE("does not dispatch until a newline arrives")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed("id");
    adapter.poll();

    REQUIRE(uart.written().empty());

    uart.feed(" 5\n");
    adapter.poll();

    REQUIRE(uart.written() == "OK\n");
}

TEST_CASE("strips a trailing carriage return")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed("id 5\r\n");
    adapter.poll();

    REQUIRE(uart.written() == "OK\n");
    REQUIRE(session.draft().id() == NodeId(5));
}

TEST_CASE("skips blank lines")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed("\n");
    adapter.poll();

    REQUIRE(uart.written().empty());
}

TEST_CASE("processes multiple buffered lines in one poll")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed("id 5\nid 6\n");
    adapter.poll();

    REQUIRE(uart.written() == "OK\nOK\n");
    REQUIRE(session.draft().id() == NodeId(6));
}

TEST_CASE("reboot sets rebootRequested and stops processing further input")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed("reboot\nid 7\n");
    adapter.poll();

    REQUIRE(uart.written() == "REBOOTING\n");
    REQUIRE(adapter.rebootRequested());
    REQUIRE(session.draft().id() != NodeId(7));
}

TEST_CASE("serial polling yields with bytes still waiting in a continuous input burst")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed(std::string(8192, 'x'));
    adapter.poll();

    REQUIRE(uart.available());
    REQUIRE(uart.written().empty());
}

TEST_CASE("discards the entire overlong line and accepts the next full command")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    SerialCommissioningAdapter adapter(uart, session);

    uart.feed(std::string(8192, 'x') + " reboot\n");
    while (uart.available())
    {
        adapter.poll();
    }

    REQUIRE(uart.written() == "ERROR: command line too long\n");
    REQUIRE_FALSE(adapter.rebootRequested());

    uart.feed("id 7\r\n");
    adapter.poll();

    REQUIRE(uart.written() == "ERROR: command line too long\nOK\n");
    REQUIRE(session.draft().id() == NodeId(7));
}

TEST_CASE("routes recovery commands through the wired port while regular commissioning still works")
{
    FakeConfigStore store;
    CommissioningSession session(store);
    FakeUartPort uart;
    RecordingRecovery recovery;
    SerialCommissioningAdapter adapter(uart, session, &recovery);

    uart.feed("recovery\nrecovery 4 thrown\nrecovery reset\nid 5\n");
    adapter.poll();

    REQUIRE(uart.written() == "Waiting for turnout 4\n4 thrown\nRecovery reset\nOK\n");
    REQUIRE(session.draft().id() == NodeId(5));
}
