// lib/McsCore/src/adapters/CaptivePortalServer.h
#pragma once

#ifdef ARDUINO

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include <string>

#include "domain/MacAddress.h"
#include "domain/SetupApName.h"
#include "domain/WebFormSubmission.h"
#include "adapters/WebFormCommissioningAdapter.h"
#include "domain/SetupFormRenderer.h"
#include "ports/DirectionRecovery.h"

class CaptivePortalServer
{
public:
    CaptivePortalServer(WebFormCommissioningAdapter& adapter, MacAddress apMac, DirectionRecovery* recovery = nullptr,
        bool reviewingOlderConfig = false)
        : adapter_(adapter), apMac_(apMac), webServer_(80), recovery_(recovery),
          reviewingOlderConfig_(reviewingOlderConfig)
    {
    }

    bool begin()
    {
        std::string apName = SetupApName::from(apMac_);
        if (!WiFi.softAP(apName.c_str()))
        {
            return false;
        }

        IPAddress apIp = WiFi.softAPIP();
        dnsServer_.start(53, "*", apIp);

        webServer_.on("/", [this]() { handleRoot(); });
        webServer_.on("/submit", HTTP_POST, [this]() { handleSubmit(); });
        if (recovery_ != nullptr)
        {
            webServer_.on("/recovery", HTTP_GET, [this]() { handleRecovery(); });
            webServer_.on("/recovery", HTTP_POST, [this]() { handleRecoveryPost(); });
        }
        webServer_.onNotFound([this]() { handleRoot(); });
        webServer_.begin();
        return true;
    }

    // Non-blocking - call repeatedly from a loop. No delay().
    void poll()
    {
        dnsServer_.processNextRequest();
        webServer_.handleClient();
    }

private:
    bool requireSetupNetwork()
    {
        // A recovery AP can coexist with the station link used by MQTT.
        if (webServer_.client().localIP() == WiFi.softAPIP())
        {
            return true;
        }
        webServer_.send(403, "text/plain", "Connect to the controller's setup Wi-Fi.");
        return false;
    }

    void handleRoot()
    {
        if (requireSetupNetwork())
        {
            const auto page = SetupFormRenderer::render(adapter_.currentValues(), recovery_ != nullptr,
                reviewingOlderConfig_);
            webServer_.send(200, "text/html", page.c_str());
        }
    }

    void handleSubmit()
    {
        if (!requireSetupNetwork())
        {
            return;
        }
        WebFormSubmission form = readForm();
        std::string response = adapter_.submit(form);
        webServer_.send(200, "text/plain", response.c_str());
    }

    void handleRecovery()
    {
        if (requireSetupNetwork())
        {
            sendRecoveryPage();
        }
    }

    void handleRecoveryPost()
    {
        if (!requireSetupNetwork())
        {
            return;
        }
        const auto action = webServer_.arg("recovery_action");
        if (action == "reset")
        {
            sendRecoveryPage(recovery_->reset());
            return;
        }
        const auto channel = webServer_.arg("recovery_channel");
        const auto direction = webServer_.arg("recovery_direction");
        if (action != "stage" || channel.length() != 1 || channel[0] < '1' || channel[0] > '8'
            || (direction != "closed" && direction != "thrown"))
        {
            sendRecoveryPage("Choose a turnout channel and a direction.");
            return;
        }
        const auto requested = direction == "closed" ? TurnoutPosition::closed() : TurnoutPosition::thrown();
        sendRecoveryPage(recovery_->stage(channel[0] - '0', requested));
    }

    void sendRecoveryPage(const std::string& response = {})
    {
        const auto page = SetupFormRenderer::renderDirectionRecovery(recovery_->status(), response);
        webServer_.send(200, "text/html", page.c_str());
    }

    WebFormSubmission readForm()
    {
        WebFormSubmission form;
        form.nodeId = webServer_.arg("id").c_str();
        form.wifiSsid = webServer_.arg("wifi_ssid").c_str();
        form.wifiPassword = webServer_.arg("wifi_password").c_str();
        form.clearWifiPassword = webServer_.arg("clear_wifi_password") == "1";
        form.brokerHost = webServer_.arg("broker_hostname").c_str();
        for (std::size_t i = 0; i < form.brokerHostOctets.size(); ++i)
        {
            form.brokerHostOctets[i] = webServer_.arg(("broker_host_" + std::to_string(i + 1)).c_str()).c_str();
        }
        form.brokerPort = webServer_.arg("broker_port").c_str();

        for (size_t i = 0; i < form.turnouts.size(); ++i)
        {
            std::string prefix = "t" + std::to_string(i + 1) + "_";
            form.turnouts[i].pin = webServer_.arg((prefix + "pin").c_str()).c_str();
            form.turnouts[i].orientation = webServer_.arg((prefix + "orientation").c_str()).c_str();
            form.turnouts[i].locoNetAddress = webServer_.arg((prefix + "addr").c_str()).c_str();
        }

        return form;
    }

    WebFormCommissioningAdapter& adapter_;
    MacAddress apMac_;
    DNSServer dnsServer_;
    WebServer webServer_;
    DirectionRecovery* recovery_;
    bool reviewingOlderConfig_;
};

#endif
