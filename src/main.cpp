#include <Arduino.h>
#include <esp_system.h>

#include "adapters/ArduinoClock.h"
#include "adapters/CaptivePortalServer.h"
#include "adapters/ControllerDirectionRecovery.h"
#include "adapters/ControllerNode.h"
#include "adapters/EspDeviceIdentity.h"
#include "adapters/EspDigitalInput.h"
#include "adapters/EspDigitalOutput.h"
#include "adapters/EspUartPort.h"
#include "adapters/NvsConfigStore.h"
#include "adapters/NvsDirectionStore.h"
#include "adapters/NvsSetupModeRequestStore.h"
#include "adapters/SerialCommissioningAdapter.h"
#include "adapters/SingleLedBlinkIndicator.h"
#include "adapters/WebFormCommissioningAdapter.h"
#include "domain/BootButtonGestures.h"
#include "domain/BootModeSelector.h"
#include "domain/CommissioningSession.h"
#include "domain/MotorDriverEnable.h"
#include "domain/StatusLedArbiter.h"

namespace
{
// GPIO 2 is the shared TB6612 standby net. Only the dedicated red LED
// on GPIO 23 is used for UI patterns.
constexpr int kStandbyPin = 2;
constexpr int kStatusLedPin = 23;

ControllerNode* node = nullptr;
SerialCommissioningAdapter* serialAdapter = nullptr;
WebFormCommissioningAdapter* webAdapter = nullptr;
CaptivePortalServer* portal = nullptr;
NvsSetupModeRequestStore* setupRequests = nullptr;
EspDigitalInput* bootInput = nullptr;
EspDigitalOutput* statusLed = nullptr;
ArduinoClock* clockInput = nullptr;
SingleLedBlinkIndicator* bootIndicator = nullptr;
StatusLedArbiter* normalLed = nullptr;
BootButtonGestures gestures;

const char* bootName(BootMode mode)
{
    switch (mode)
    {
    case BootMode::Normal: return "normal";
    case BootMode::NeedsCommissioning: return "needs commissioning";
    case BootMode::WirelessSetup: return "wireless setup";
    }
    return "unknown";
}

const char* configurationName(ConfigurationState state)
{
    switch (state)
    {
    case ConfigurationState::Current: return "current";
    case ConfigurationState::Older: return "older supported format";
    case ConfigurationState::Missing: return "missing";
    case ConfigurationState::Corrupt: return "corrupt";
    case ConfigurationState::ReadError: return "read error";
    }
    return "unknown";
}
}

void setup()
{
    static EspDigitalOutput standby(kStandbyPin);
    static MotorDriverEnable bridge(standby);
    bridge.disable();

    static EspUartPort uart(115200);
    static NvsConfigStore configStore;
    static NvsDirectionStore directionStore;
    static ControllerDirectionRecovery recovery(configStore, directionStore);
    const auto stored = configStore.inspect();
    static CommissioningSession commissioning(configStore, stored.commissioningDraft());
    static SerialCommissioningAdapter serial(uart, commissioning, &recovery);
    serialAdapter = &serial;

    static NvsSetupModeRequestStore requestStore;
    setupRequests = &requestStore;
    const auto request = requestStore.consumeRequest();
    if (request == SetupModeRequest::StorageError)
    {
        uart.write("mtc setup request could not be read or cleared\n");
    }
    const auto mode = BootModeSelector::select(stored, request == SetupModeRequest::Requested);
    Serial.printf("mtc boot=%s reset=%d config=%s\n", bootName(mode),
        static_cast<int>(esp_reset_reason()), configurationName(stored.state));
    if (stored.olderDraft)
    {
        uart.write("mtc older config loaded as review draft; inspect and save it explicitly\n");
    }
    if (mode == BootMode::NeedsCommissioning && stored.active)
    {
        for (const auto& error : stored.active->validate())
        {
            uart.write("mtc config error: " + error.message + "\n");
        }
    }

    static EspDigitalOutput led(kStatusLedPin);
    statusLed = &led;
    static ArduinoClock clock;
    clockInput = &clock;
    static SingleLedBlinkIndicator indicator(led, clock, Duration(100));
    bootIndicator = &indicator;
    bootIndicator->show(mode);

    if (mode == BootMode::WirelessSetup)
    {
        static EspDeviceIdentity identity;
        static WebFormCommissioningAdapter form(commissioning);
        webAdapter = &form;
        static CaptivePortalServer server(form, identity.mac(), &recovery, stored.olderDraft.has_value());
        if (server.begin())
        {
            portal = &server;
        }
        else
        {
            uart.write("mtc wireless setup AP failed; USB is still available\n");
        }
        return;
    }

    static EspDigitalInput button(0, true);
    bootInput = &button;
    if (mode == BootMode::Normal)
    {
        static ControllerNode instance(*stored.active, directionStore, bridge);
        node = &instance;
        recovery.attach(instance);
        node->begin();
        static StatusLedArbiter arbiter(stored.active->id());
        normalLed = &arbiter;
    }
}

void loop()
{
    bootIndicator->update();
    BootButtonGesture gesture = BootButtonGesture::None;
    if (bootInput)
    {
        gesture = gestures.observe(bootInput->read(), clockInput->now());
        if (gesture == BootButtonGesture::WirelessSetup)
        {
            if (setupRequests->requestOnNextBoot())
            {
                ESP.restart();
                return;
            }
            Serial.println("mtc could not save wireless setup request; release and retry");
        }
    }

    serialAdapter->poll();
    if (serialAdapter->rebootRequested())
    {
        ESP.restart();
        return;
    }

    if (node)
    {
        node->tick();
        const bool identify = gesture == BootButtonGesture::Identify && !node->blocked();
        if (identify)
        {
            node->republishAllStatus();
        }
        statusLed->write(normalLed->update(clockInput->now(), node->blocked(), identify, node->directionChanged()));
    }

    if (portal)
    {
        portal->poll();
        if (webAdapter->rebootRequested())
        {
            ESP.restart();
        }
    }
}
