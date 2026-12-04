#pragma once

#include <array>
#include <string>

#include "domain/BrokerAddress.h"
#include "domain/TurnoutPins.h"
#include "domain/WebFormSubmission.h"

class SetupFormRenderer
{
public:
    // A saved SSID or broker value could contain HTML-significant
    // characters - escape before embedding in an attribute value so it
    // can't break the page or inject markup back into the same form.
    static std::string escapeHtml(const std::string& text)
    {
        std::string escaped;
        escaped.reserve(text.size());
        for (char c : text)
        {
            switch (c)
            {
            case '&':
                escaped += "&amp;";
                break;
            case '<':
                escaped += "&lt;";
                break;
            case '>':
                escaped += "&gt;";
                break;
            case '"':
                escaped += "&quot;";
                break;
            case '\'':
                escaped += "&#39;";
                break;
            default:
                escaped += c;
            }
        }
        return escaped;
    }

    static std::string render(const WebFormSubmission& values, bool directionRecoveryAvailable = false,
        bool reviewingOlderConfig = false)
    {
        const auto octets = BrokerAddress::ipv4Octets(values.brokerHost);
        const std::string hostname = octets.front().empty() ? values.brokerHost : "";

        std::string html;
        html += "<!DOCTYPE html><html><head>";
        html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
        html += "<style>" + kStyle + "</style></head><body>";
        html += "<div class='card'><h1>Tortoise Setup</h1>";
        html += "<p class='subtitle'>Configure this board's network settings</p>";
        if (reviewingOlderConfig)
        {
            html += "<p class='warning'>Review this older configuration and save it explicitly to use it.</p>";
        }
        if (directionRecoveryAvailable)
        {
            html += "<p><a href='/recovery'>Turnout direction recovery</a></p>";
        }
        html += "<form method='POST' action='/submit'>";
        html += "<label>Node ID</label><select name='id'>" + renderIdOptions(values.nodeId) + "</select>";
        html += "<label>WiFi SSID</label><input name='wifi_ssid' value='" + escapeHtml(values.wifiSsid) + "'>";
        html += "<label for='wifi_password'>WiFi Password</label>"
            "<input name='wifi_password' type='password' value='' id='wifi_password' autocomplete='new-password'>"
            "<p class='help'>Leave blank to keep the saved password.</p>"
            "<label><input name='clear_wifi_password' type='checkbox' value='1'> "
            "Clear saved password for an open network</label>";
        html += "<label>Broker IPv4 address</label><div class='octets'>";
        for (size_t i = 0; i < octets.size(); ++i)
        {
            if (i > 0)
            {
                html += "<span>.</span>";
            }
            html += "<input name='broker_host_" + std::to_string(i + 1)
                + "' type='number' min='0' max='255' value='" + escapeHtml(octets[i]) + "'>";
        }
        html += "</div>";
        html += "<label for='broker_hostname'>Broker hostname</label><input id='broker_hostname' name='broker_hostname' value='"
            + escapeHtml(hostname) + "'>";
        html += "<p class='help'>Enter an IPv4 address or a hostname. Leave both blank for mDNS discovery only.</p>";
        html += "<label>Broker Port</label><input name='broker_port' type='number' value='"
            + escapeHtml(values.brokerPort) + "' min='1' max='65535' required>";
        html += "<details><summary>Advanced: Turnout Wiring</summary>";
        html += "<p class='warning'>Saving this form applies pin assignments to every "
            "channel below, including ones you don't change here.</p>";
        html += "<p class='warning'>Select not wired for unused outputs.</p>";
        for (size_t i = 0; i < values.turnouts.size(); ++i)
        {
            html += renderTurnoutChannel(static_cast<int>(i) + 1, values.turnouts[i]);
        }
        html += "</details>";
        html += "<button type='submit'>Save</button>";
        html += "</form></div></body></html>";
        return html;
    }

    static std::string renderDirectionRecovery(const std::string& status, const std::string& response = {})
    {
        std::string html = "<!doctype html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'>";
        html += "<style>" + kStyle + "pre{white-space:pre-wrap}</style></head><body>";
        html += "<main class='card'><h1>Turnout direction recovery</h1>";
        if (!response.empty())
        {
            html += "<p role='status'>" + escapeHtml(response) + "</p>";
        }
        html += "<pre>" + escapeHtml(status) + "</pre><p><a href='/recovery'>Refresh status</a></p>";
        html += "<p>The motor bridges stay disabled during wireless setup. After staging local directions, restart the board. "
            "Normal startup collects any remaining MQTT directions before enabling the bridges.</p>";
        html += "<form method='post' action='/recovery'>"
            "<label for='recovery_channel'>Turnout channel</label><select id='recovery_channel' name='recovery_channel' required>"
            "<option value='' selected>Choose a channel</option>";
        for (int channel = 1; channel <= 8; ++channel)
        {
            const auto number = std::to_string(channel);
            html += "<option value='" + number + "'>" + number + "</option>";
        }
        html += "</select><label for='recovery_direction'>Direction</label>"
            "<select id='recovery_direction' name='recovery_direction' required>"
            "<option value='' selected>Choose a direction</option><option value='closed'>Closed</option>"
            "<option value='thrown'>Thrown</option></select>"
            "<button type='submit' name='recovery_action' value='stage'>Set initial direction</button></form>";
        html += "<form method='post' action='/recovery'>"
            "<button type='submit' name='recovery_action' value='reset'>Reset saved directions</button></form>";
        html += "<p><a href='/'>Back to setup</a></p></main></body></html>";
        return html;
    }

private:
    static std::string renderIdOptions(const std::string& selectedId)
    {
        std::string options;
        if (selectedId.empty())
        {
            options += "<option value='' disabled selected hidden>-- select --</option>";
        }
        for (int i = 1; i <= 16; ++i)
        {
            std::string value = std::to_string(i);
            options += "<option value='" + value + "'" + (value == selectedId ? " selected" : "") + ">" + value + "</option>";
        }
        return options;
    }

    template <std::size_t N>
    static std::string renderPinOptions(const std::array<int, N>& options, const std::string& selectedValue)
    {
        const std::string unwired = std::to_string(TurnoutPins::kUnwired);
        bool foundSelection = selectedValue == unwired;
        std::string html = "<option value='" + unwired + "'" + (foundSelection ? " selected" : "") + ">-- not wired --</option>";
        for (int pin : options)
        {
            std::string value = std::to_string(pin);
            const bool selected = value == selectedValue;
            html += "<option value='" + value + "'" + (selected ? " selected" : "") + ">" + value + "</option>";
            foundSelection = foundSelection || selected;
        }
        if (!foundSelection)
        {
            const std::string saved = escapeHtml(selectedValue);
            html += "<option value='" + saved + "' selected>" + saved + " (unavailable)</option>";
        }
        return html;
    }

    static std::string renderOrientationOptions(const std::string& selectedOrientation)
    {
        std::string effective = selectedOrientation.empty() ? "normal" : selectedOrientation;
        std::string html;
        html += "<option value='normal'" + std::string(effective == "normal" ? " selected" : "") + ">normal</option>";
        html += "<option value='inverted'" + std::string(effective == "inverted" ? " selected" : "") + ">inverted</option>";
        return html;
    }

    static std::string renderTurnoutChannel(int channelNumber, const WebFormTurnoutField& field)
    {
        int index = channelNumber - 1;
        std::string defaultPin = std::to_string(kDefaultPin[index]);
        std::string selectedPin = field.pin.empty() ? defaultPin : field.pin;
        std::string prefix = "t" + std::to_string(channelNumber) + "_";

        std::string html;
        html += "<fieldset><legend>Turnout " + std::to_string(channelNumber) + "</legend>";
        html += "<label>Pin</label><select name='" + prefix + "pin'>"
            + renderPinOptions(TurnoutPins::kOutput, selectedPin) + "</select>";
        html += "<label>Orientation</label><select name='" + prefix + "orientation'>"
            + renderOrientationOptions(field.orientation) + "</select>";
        html += "<label>LocoNet Address</label><input name='" + prefix + "addr' type='number' min='0' max='2048' value='"
            + escapeHtml(field.locoNetAddress) + "'>";
        if (!field.mqttWarning.empty())
        {
            html += "<p class='warning'>" + escapeHtml(field.mqttWarning) + "</p>";
        }
        html += "</fieldset>";
        return html;
    }

    static inline const std::array<int, 8> kDefaultPin{13, 14, 27, 26, 25, 33, 32, 4};

    static inline const std::string kStyle =
        "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;"
        "background:#f2f4f7;margin:0;padding:24px 16px;color:#1f2933;}"
        ".card{max-width:420px;margin:0 auto;background:#fff;border-radius:12px;"
        "box-shadow:0 1px 3px rgba(0,0,0,0.1);padding:24px;}"
        "h1{font-size:1.25rem;margin:0 0 4px;}"
        ".subtitle{color:#6b7280;font-size:0.875rem;margin:0 0 20px;}"
        "label{display:block;font-size:0.8rem;font-weight:600;color:#374151;margin:16px 0 4px;}"
        "input,select{width:100%;box-sizing:border-box;padding:8px 10px;border:1px solid #d1d5db;"
        "border-radius:6px;font-size:0.95rem;}"
        "input[type=checkbox]{width:auto;}"
        ".help{color:#6b7280;font-size:0.8rem;margin:8px 0 0;}"
        ".octets{display:flex;align-items:center;gap:6px;}"
        ".octets input{width:4rem;text-align:center;flex:none;}"
        ".octets span{color:#9ca3af;}"
        "button{margin-top:24px;width:100%;padding:10px;background:#2563eb;color:#fff;"
        "border:none;border-radius:6px;font-size:1rem;font-weight:600;cursor:pointer;}"
        "button:hover{background:#1d4ed8;}"
        "details{margin-top:20px;}"
        "summary{cursor:pointer;font-size:0.85rem;font-weight:600;color:#374151;}"
        "fieldset{border:1px solid #e5e7eb;border-radius:8px;margin-top:12px;padding:8px 12px 12px;}"
        "legend{font-size:0.8rem;font-weight:600;color:#374151;padding:0 4px;}"
        ".warning{color:#b45309;font-size:0.8rem;margin:8px 0 0;}";
};
