#pragma once

#ifdef ARDUINO

#include <array>
#include <cstdio>
#include <string>

#include "domain/NodeConfig.h"
#include "domain/TurnoutId.h"
#include "domain/Duration.h"
#include "domain/CommandTrace.h"
#include "domain/Turnout.h"
#include "domain/TurnoutRegistry.h"
#include "adapters/ArduinoClock.h"
#include "adapters/EspDigitalOutput.h"
#include "adapters/WiFiLink.h"
#include "adapters/MqttLink.h"
#include "adapters/MqttRecoveryEpoch.h"
#include "adapters/EspDeviceIdentity.h"
#include "adapters/EspMdnsResolver.h"
#include "application/BrokerAddressResolver.h"
#include "adapters/Loco2MqttPositionReporter.h"
#include "adapters/Loco2MqttCommandReceipt.h"
#include "domain/PeriodicPositionRepublisher.h"
#include "adapters/Loco2MqttCommandSource.h"
#include "adapters/NodeIdentityGate.h"
#include "application/NodePresenceAnnouncer.h"
#include "domain/GatedCommandSink.h"
#include "domain/NodeIdentityGuard.h"
#include "domain/NodePresenceTopics.h"

class ControllerNode
{
public:
    ControllerNode(const NodeConfig& config, DirectionStore& store, MotorDriverEnable& bridge)
        : config_(config), registry_(config, configuredTurnouts(), store, bridge)
    {
    }

    void begin()
    {
        registry_.begin();

        wifiLink_.begin(config_.wifi().ssid(), config_.wifi().password());

        mqttLink_.subscribe(presenceTopics_.macTopic(), [this](const std::string& mac) {
            identityGuard_.onMacObserved(mac);
        });
        commandSource_.listen();
        lastRecoveryStatus_ = registry_.recoveryStatus();
        Serial.printf("mtc recovery=%s pending=0x%02x\n", recoveryLabel(lastRecoveryStatus_),
            static_cast<unsigned>(registry_.awaitingDirections()));
    }

    void tick()
    {
        wifiLink_.poll();
        const bool wifiConnected = wifiLink_.connected();
        if (!wifiConnected || !mqttLink_.connected())
        {
            mqttEpoch_.observe(mqttLink_, false);
            discardRemoteDirections();
        }
        if (wifiConnected)
        {
            pollMqtt();
        }

        const bool connected = wifiConnected && mqttLink_.connected();
        const auto epoch = mqttEpoch_.observe(mqttLink_, connected);
        if (epoch.discardPending)
        {
            discardRemoteDirections();
        }
        if (connected && (registry_.enabled() || epoch.canStageDirections))
        {
            commandSource_.poll();
        }
        else if (connected)
        {
            commandSource_.discardPending();
        }
        announcer_.update(connected);
        const auto result = registry_.tick(blocked());
        if (result.persistence == DirectionWriteResult::Unchanged
            || result.persistence == DirectionWriteResult::Indeterminate)
        {
            const auto fault = result.persistence == DirectionWriteResult::Unchanged
                ? CommandTraceAction::StorageFailed : CommandTraceAction::StorageUnverified;
            trace_.record({clock_.nowMilliseconds(), fault, 0, 0, false});
        }
        changed_ = result.changedChannels != 0;
        logRecoveryStatus();
        flushTrace();
        commandReceipts_.flush(connected);
        republisher_.update(clock_.now(), connected && !blocked() && registry_.enabled());
    }

    // Forces every turnout to republish its last commanded position over MQTT,
    // regardless of whether it has changed since the last publish. Used by
    // the identify short-press so JMRI (or a human checking mosquitto_sub)
    // can get a full resync on demand.
    void republishAllStatus()
    {
        if (!blocked() && registry_.enabled())
        {
            registry_.reportAll();
        }
    }

    // True once another board has been seen announcing this node's id (its
    // MAC differs from ours on the shared presence topic). Turnout commands
    // are dropped from then on - src/main.cpp drives a distinct error blink
    // pattern instead of the normal identify blink.
    bool blocked() const
    {
        return identityGuard_.collisionDetected();
    }


    bool directionChanged() const
    {
        return changed_;
    }

    bool matchesMapping(const NodeConfig& config) const
    {
        return DirectionSnapshot(config_).matchesMapping(DirectionSnapshot(config));
    }

    bool stageLocalDirection(int channel, TurnoutPosition position)
    {
        return registry_.stageLocalDirection(channel, position);
    }

    DirectionWriteResult resetDirections()
    {
        return registry_.resetDirections();
    }

    std::string recoveryStatus() const
    {
        std::string status = recoveryLabel(registry_.recoveryStatus());
        if (blocked())
        {
            status += ". Duplicate node ID blocks new commands and recovery enable.";
        }
        const auto missing = registry_.awaitingDirections();
        if ((missing & DirectionSnapshot(config_).addressedChannels()) != 0
            && !MqttRecoveryEpoch::supported(mqttLink_))
        {
            status += ". MQTT recovery requires a connection-aware mcs-net build.";
        }
        if (missing != 0)
        {
            status += ". Awaiting channels:";
            for (std::size_t i = 0; i < config_.turnouts().size(); ++i)
            {
                if (missing & DirectionSnapshot::channelBit(i))
                {
                    status += " " + std::to_string(i + 1);
                }
            }
        }
        return status;
    }

private:
    using RecoveryStatus = TurnoutRegistry::RecoveryStatus;

    static const char* recoveryLabel(RecoveryStatus status)
    {
        switch (status)
        {
        case RecoveryStatus::Enabled: return "bridges enabled";
        case RecoveryStatus::NoWiredChannels: return "no wired turnouts";
        case RecoveryStatus::Missing: return "saved directions missing";
        case RecoveryStatus::Corrupt: return "saved directions corrupt";
        case RecoveryStatus::ReadError: return "saved directions unreadable";
        case RecoveryStatus::Mismatched: return "saved directions use different wiring";
        case RecoveryStatus::Incomplete: return "waiting for directions";
        case RecoveryStatus::WriteFailed: return "direction write failed";
        case RecoveryStatus::Indeterminate: return "direction state unverified";
        }
        return "unknown recovery state";
    }

    void pollMqtt()
    {
        if (!mqttStarted_)
        {
            mqttStarted_ = true;
            mqttLink_.begin(config_.broker().host(), config_.broker().port());
            return;
        }
        mqttLink_.poll();
    }

    void discardRemoteDirections()
    {
        commandSource_.discardPending();
        registry_.discardRemoteRecoveryDirections();
    }

    void recordTrace(CommandTraceAction action, int channel, TurnoutPosition position, bool applied)
    {
        const auto index = static_cast<std::size_t>(channel - 1);
        const auto& turnout = config_.turnouts()[index];
        trace_.record({clock_.nowMilliseconds(), action, channel, config_.locoNetAddresses()[index],
            position == TurnoutPosition::thrown(), turnout.outputPin(),
            applied ? static_cast<int>(turnout.orientation().toLevel(position) == Level::High) : -1});
    }

    EspDigitalOutput directionOutput(std::size_t index)
    {
        return EspDigitalOutput(config_.turnouts()[index].outputPin(), [this, index](Level level) {
            const auto thrown = TurnoutPosition::thrown();
            const auto& orientation = config_.turnouts()[index].orientation();
            const auto position = orientation.toLevel(thrown) == level ? thrown : TurnoutPosition::closed();
            recordTrace(CommandTraceAction::Applied, static_cast<int>(index + 1), position, true);
        });
    }

    void flushTrace()
    {
        const auto* event = trace_.front();
        if (!event)
        {
            return;
        }
        char line[112];
        const int length = event->channel == 0
            ? std::snprintf(line, sizeof(line), "mtc t=%lu %s dropped=%lu\n",
                event->milliseconds, traceAction(event->action), trace_.dropped())
            : std::snprintf(line, sizeof(line), "mtc t=%lu %s ch=%d addr=%d dir=%s pin=%d level=%d dropped=%lu\n",
                event->milliseconds, traceAction(event->action), event->channel, event->address,
                event->thrown ? "THROWN" : "CLOSED", event->pin, event->level, trace_.dropped());
        if (length > 0 && static_cast<std::size_t>(length) < sizeof(line) && Serial.availableForWrite() >= length)
        {
            Serial.write(reinterpret_cast<const uint8_t*>(line), static_cast<std::size_t>(length));
            trace_.pop();
        }
    }

    static const char* traceAction(CommandTraceAction action)
    {
        switch (action)
        {
        case CommandTraceAction::Applied: return "apply";
        case CommandTraceAction::Received: return "receive";
        case CommandTraceAction::Blocked: return "block";
        case CommandTraceAction::StorageFailed: return "storage write failed";
        case CommandTraceAction::StorageUnverified: return "storage state unverified";
        }
        return "unknown";
    }

    void logRecoveryStatus()
    {
        const auto current = registry_.recoveryStatus();
        if (lastRecoveryStatus_ != current)
        {
            Serial.printf("mtc recovery=%s pending=0x%02x\n", recoveryLabel(current),
                static_cast<unsigned>(registry_.awaitingDirections()));
            lastRecoveryStatus_ = current;
        }
    }

    static TurnoutId globalTurnoutId(const NodeConfig& config, int channel)
    {
        return TurnoutId::forNode(config.id().value(), channel);
    }

    static constexpr unsigned long kLinkRetryMs = 5000;
    static constexpr unsigned long kBrokerLookupIntervalMs = 60000;
    static constexpr unsigned long kPositionRepublishMs = 30000;

    const NodeConfig config_;
    ArduinoClock clock_;

    std::array<EspDigitalOutput, 8> outputs_{
        directionOutput(0), directionOutput(1), directionOutput(2), directionOutput(3),
        directionOutput(4), directionOutput(5), directionOutput(6), directionOutput(7)};

    WiFiLink wifiLink_{clock_, kLinkRetryMs};

    EspDeviceIdentity deviceIdentity_;
    const std::string macSuffix_{deviceIdentity_.mac().lastFourHexDigits()};
    const NodePresenceTopics presenceTopics_{"mcs/turnout", config_.id().value()};
    EspMdnsResolver mdnsResolver_{"maltbee-turnout-" + macSuffix_};
    BrokerAddressResolver brokerAddressResolver_{mdnsResolver_, clock_, kBrokerLookupIntervalMs};

    MqttLink mqttLink_{
        clock_,
        kLinkRetryMs,
        "maltbee-turnout-" + macSuffix_,
        presenceTopics_.statusTopic(),
        "offline",
        brokerAddressResolver_};

    Loco2MqttPositionReporter positionReporter_{mqttLink_, config_.id().value(), config_.mqttTurnoutAddresses()};

    std::array<Turnout, 8> configuredTurnouts()
    {
        return {
            Turnout(globalTurnoutId(config_, 1), outputs_[0], config_.turnouts()[0].orientation(),
                    positionReporter_),
            Turnout(globalTurnoutId(config_, 2), outputs_[1], config_.turnouts()[1].orientation(),
                    positionReporter_),
            Turnout(globalTurnoutId(config_, 3), outputs_[2], config_.turnouts()[2].orientation(),
                    positionReporter_),
            Turnout(globalTurnoutId(config_, 4), outputs_[3], config_.turnouts()[3].orientation(),
                    positionReporter_),
            Turnout(globalTurnoutId(config_, 5), outputs_[4], config_.turnouts()[4].orientation(),
                    positionReporter_),
            Turnout(globalTurnoutId(config_, 6), outputs_[5], config_.turnouts()[5].orientation(),
                    positionReporter_),
            Turnout(globalTurnoutId(config_, 7), outputs_[6], config_.turnouts()[6].orientation(),
                    positionReporter_),
            Turnout(globalTurnoutId(config_, 8), outputs_[7], config_.turnouts()[7].orientation(),
                    positionReporter_)};
    }

    TurnoutRegistry registry_;

    PeriodicPositionRepublisher republisher_{registry_, Duration(kPositionRepublishMs)};

    NodeIdentityGuard identityGuard_{macSuffix_};
    NodeIdentityGate identityGate_{identityGuard_};
    Loco2MqttCommandReceipt commandReceipts_{mqttLink_, config_.id().value(), config_.mqttTurnoutAddresses()};
    GatedCommandSink gatedSink_{registry_, identityGate_, [this](TurnoutId id, TurnoutPosition position, bool open) {
        commandReceipts_.record(id, position);
        recordTrace(open ? CommandTraceAction::Received : CommandTraceAction::Blocked,
            id.channel(), position, false);
    }};
    Loco2MqttCommandSource commandSource_{mqttLink_, gatedSink_, config_.id().value(), config_.mqttTurnoutAddresses()};
    NodePresenceAnnouncer announcer_{mqttLink_, clock_, presenceTopics_, macSuffix_};
    CommandTrace trace_;
    MqttRecoveryEpoch mqttEpoch_;
    RecoveryStatus lastRecoveryStatus_ = RecoveryStatus::Incomplete;
    bool mqttStarted_ = false;
    bool changed_ = false;
};

#endif
