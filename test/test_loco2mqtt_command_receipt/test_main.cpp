#include <array>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "adapters/Loco2MqttCommandReceipt.h"
#include "adapters/Loco2MqttCommandSource.h"
#include "domain/GatedCommandSink.h"
#include "support/FakeCommandGate.h"
#include "support/FakeTurnoutCommandSink.h"
#include "testing/FakeMqttTransport.h"

namespace
{
struct ReceiptPath
{
    FakeMqttTransport mqtt;
    FakeTurnoutCommandSink turnout;
    FakeCommandGate gate{true};
    const std::array<int, 8> addresses{0, 41};
    Loco2MqttCommandReceipt receipts{mqtt, 3, addresses};
    GatedCommandSink observedTurnout{turnout, gate, [this](TurnoutId id, TurnoutPosition position, bool) {
        receipts.record(id, position);
    }};
    Loco2MqttCommandSource commands{mqtt, observedTurnout, 3, addresses};

    ReceiptPath()
    {
        commands.listen();
    }
};
}

TEST_CASE_METHOD(ReceiptPath, "A valid LocoNet message produces a non-retained receipt on the board and address topic")
{
    REQUIRE(mqtt.subscribedTopics == std::vector<std::string>{"loconet/turnout/41/state"});
    mqtt.deliver("loconet/turnout/41/state", "THROWN");
    commands.poll();

    REQUIRE(turnout.commands().size() == 1);
    REQUIRE(mqtt.published.empty());

    receipts.flush(true);
    REQUIRE(mqtt.published.size() == 1);
    const auto& message = mqtt.published.front();
    CHECK(message.topic == "mtc/3/turnout/41/received");
    CHECK(message.payload == "THROWN");
    CHECK_FALSE(message.retained);

    receipts.flush(true);
    REQUIRE(mqtt.published.size() == 1);
}

TEST_CASE_METHOD(ReceiptPath, "Repeated and blocked commands each produce a receipt")
{
    mqtt.deliver("loconet/turnout/41/state", "CLOSED");
    mqtt.deliver("loconet/turnout/41/state", "CLOSED");
    commands.poll();
    REQUIRE(turnout.commands().size() == 2);

    gate.setOpen(false);
    mqtt.deliver("loconet/turnout/41/state", "THROWN");
    commands.poll();
    REQUIRE(turnout.commands().size() == 2);

    receipts.flush(true);
    REQUIRE(mqtt.published.size() == 3);
    CHECK(mqtt.published[0].payload == "CLOSED");
    CHECK(mqtt.published[1].payload == "CLOSED");
    CHECK(mqtt.published[2].payload == "THROWN");
}

TEST_CASE_METHOD(ReceiptPath, "A receipt topic and malformed state cannot act as a command or generate a receipt")
{
    mqtt.deliver("mtc/3/turnout/41/received", "THROWN");
    mqtt.deliver("loconet/turnout/41/state", "UNKNOWN");
    commands.poll();
    receipts.flush(true);

    REQUIRE(turnout.commands().empty());
    REQUIRE(mqtt.published.empty());
}

TEST_CASE_METHOD(ReceiptPath, "Receipts pending at disconnect are not replayed")
{
    mqtt.deliver("loconet/turnout/41/state", "THROWN");
    commands.poll();
    receipts.flush(false);

    mqtt.deliver("loconet/turnout/41/state", "CLOSED");
    commands.poll();
    receipts.flush(true);

    REQUIRE(mqtt.published.size() == 1);
    CHECK(mqtt.published.front().payload == "CLOSED");
}
