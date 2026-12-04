#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>

#include "domain/SetupFormRenderer.h"

namespace
{
std::string extractSelect(const std::string& html, const std::string& selectName)
{
    std::string marker = "name='" + selectName + "'>";
    size_t start = html.find(marker);
    if (start == std::string::npos)
    {
        return "";
    }
    size_t end = html.find("</select>", start);
    return html.substr(start, end - start);
}
}


TEST_CASE("splitIpv4Octets splits a valid dotted quad")
{
    std::array<std::string, 4> octets = BrokerAddress::ipv4Octets("192.168.1.13");

    REQUIRE(octets[0] == "192");
    REQUIRE(octets[1] == "168");
    REQUIRE(octets[2] == "1");
    REQUIRE(octets[3] == "13");
}

TEST_CASE("splitIpv4Octets returns all-blank for an empty host")
{
    std::array<std::string, 4> octets = BrokerAddress::ipv4Octets("");

    REQUIRE(octets == std::array<std::string, 4>{"", "", "", ""});
}

TEST_CASE("splitIpv4Octets returns all-blank for a hostname")
{
    std::array<std::string, 4> octets = BrokerAddress::ipv4Octets("mqtt.local");

    REQUIRE(octets == std::array<std::string, 4>{"", "", "", ""});
}

TEST_CASE("splitIpv4Octets returns all-blank when an octet is out of range")
{
    std::array<std::string, 4> octets = BrokerAddress::ipv4Octets("192.168.1.999");

    REQUIRE(octets == std::array<std::string, 4>{"", "", "", ""});
}

TEST_CASE("splitIpv4Octets returns all-blank for the wrong number of parts")
{
    std::array<std::string, 4> octets = BrokerAddress::ipv4Octets("192.168.1");

    REQUIRE(octets == std::array<std::string, 4>{"", "", "", ""});
}

TEST_CASE("escapeHtml escapes ampersand, angle brackets, and quotes")
{
    std::string escaped = SetupFormRenderer::escapeHtml("Tom & Jerry's \"Layout\" <shed>");

    REQUIRE(escaped == "Tom &amp; Jerry&#39;s &quot;Layout&quot; &lt;shed&gt;");
}

TEST_CASE("escapeHtml leaves ordinary text unchanged")
{
    REQUIRE(SetupFormRenderer::escapeHtml("Layout Room") == "Layout Room");
}

TEST_CASE("render selects the placeholder when node id is empty")
{
    WebFormSubmission values;
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("<option value='' disabled selected hidden>-- select --</option>") != std::string::npos);
    REQUIRE(html.find("<option value='5' selected>5</option>") == std::string::npos);
}

TEST_CASE("render marks the saved node id as selected")
{
    WebFormSubmission values;
    values.nodeId = "5";
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("<option value='5' selected>5</option>") != std::string::npos);
    REQUIRE(html.find("disabled selected hidden") == std::string::npos);
}

TEST_CASE("render HTML-escapes the WiFi SSID and keeps the password field blank")
{
    WebFormSubmission values;
    values.wifiSsid = "Tom & Jerry's";
    values.wifiPassword = "pa\"ss";
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("name='wifi_ssid' value='Tom &amp; Jerry&#39;s'") != std::string::npos);
    REQUIRE(html.find("name='wifi_password' type='password' value=''") != std::string::npos);
    REQUIRE(html.find("pa&quot;ss") == std::string::npos);
    REQUIRE(html.find("name='clear_wifi_password' type='checkbox'") != std::string::npos);
}

TEST_CASE("render pre-fills the broker host octet boxes from a saved IP")
{
    WebFormSubmission values;
    values.brokerHost = "192.168.1.13";
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("name='broker_host_1' type='number' min='0' max='255' value='192'") != std::string::npos);
    REQUIRE(html.find("name='broker_host_4' type='number' min='0' max='255' value='13'") != std::string::npos);
}

TEST_CASE("render leaves broker host octet boxes blank for an invalid saved host")
{
    WebFormSubmission values;
    values.brokerHost = "not-an-ip";
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("name='broker_host_1' type='number' min='0' max='255' value=''") != std::string::npos);
}

TEST_CASE("render pre-fills the broker port")
{
    WebFormSubmission values;
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("name='broker_port' type='number' value='1883'") != std::string::npos);
}

TEST_CASE("setup links direction recovery and identifies an older config draft")
{
    const auto html = SetupFormRenderer::render(WebFormSubmission{}, true, true);

    REQUIRE(html.find("href='/recovery'") != std::string::npos);
    REQUIRE(html.find("Review this older configuration") != std::string::npos);
}

TEST_CASE("direction recovery uses its own POST actions and escapes displayed status")
{
    const auto html = SetupFormRenderer::renderDirectionRecovery("Waiting for <channel 4>", "Save & retry");

    REQUIRE(html.find("Waiting for &lt;channel 4&gt;") != std::string::npos);
    REQUIRE(html.find("Save &amp; retry") != std::string::npos);
    REQUIRE(html.find("action='/recovery'") != std::string::npos);
    REQUIRE(html.find("name='recovery_action' value='stage'") != std::string::npos);
    REQUIRE(html.find("name='recovery_action' value='reset'") != std::string::npos);
    REQUIRE(html.find("action='/submit'") == std::string::npos);
    REQUIRE(html.find("bridges stay disabled during wireless setup") != std::string::npos);
    REQUIRE(html.find("restart the board") != std::string::npos);
}

TEST_CASE("render includes a collapsed Advanced Turnout Wiring section")
{
    WebFormSubmission values;
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("<details>") != std::string::npos);
    REQUIRE(html.find("<summary>Advanced: Turnout Wiring</summary>") != std::string::npos);
}

TEST_CASE("render warns that saving applies pin assignments to every channel")
{
    WebFormSubmission values;
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    size_t summaryPos = html.find("<summary>Advanced: Turnout Wiring</summary>");
    size_t warningPos = html.find(
        "<p class='warning'>Saving this form applies pin assignments to every "
        "channel below, including ones you don't change here.</p>");

    REQUIRE(summaryPos != std::string::npos);
    REQUIRE(warningPos != std::string::npos);
    REQUIRE(warningPos > summaryPos);
}

TEST_CASE("render defaults each channel's pin dropdown to its documented GPIO when unset")
{
    WebFormSubmission values;
    values.brokerPort = "1883";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(extractSelect(html, "t1_pin").find("<option value='13' selected>13</option>") != std::string::npos);
    REQUIRE(extractSelect(html, "t8_pin").find("<option value='4' selected>4</option>") != std::string::npos);
}

TEST_CASE("render omits contact feedback and movement timing fields for every turnout")
{
    std::string html = SetupFormRenderer::render(WebFormSubmission{});

    for (int channel = 1; channel <= 8; ++channel)
    {
        const std::string field = "name='t" + std::to_string(channel) + "_";
        CHECK(html.find(field + "fb'") == std::string::npos);
        CHECK(html.find(field + "settle'") == std::string::npos);
        CHECK(html.find(field + "timeout'") == std::string::npos);
    }
}

TEST_CASE("render selects a saved pin over the documented default")
{
    WebFormSubmission values;
    values.brokerPort = "1883";
    values.turnouts[0].pin = "19";

    std::string html = SetupFormRenderer::render(values);

    std::string pinSelect = extractSelect(html, "t1_pin");
    REQUIRE(pinSelect.find("<option value='19' selected>19</option>") != std::string::npos);
    REQUIRE(pinSelect.find("<option value='13' selected>13</option>") == std::string::npos);
}

TEST_CASE("render retains an intentionally unwired pin in its dropdown")
{
    WebFormSubmission values;
    values.turnouts[0].pin = "-1";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(extractSelect(html, "t1_pin").find("<option value='-1' selected>") != std::string::npos);
}

TEST_CASE("render identifies an unavailable saved GPIO instead of selecting a different one")
{
    WebFormSubmission values;
    values.turnouts[0].pin = "2";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(extractSelect(html, "t1_pin").find("<option value='2' selected>2 (unavailable)</option>")
        != std::string::npos);
}

TEST_CASE("render defaults orientation to normal when unset and reflects a saved inverted value")
{
    WebFormSubmission values;
    values.brokerPort = "1883";
    values.turnouts[1].orientation = "inverted";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(extractSelect(html, "t1_orientation").find("<option value='normal' selected>normal</option>") != std::string::npos);
    REQUIRE(extractSelect(html, "t2_orientation").find("<option value='inverted' selected>inverted</option>") != std::string::npos);
}

TEST_CASE("render includes a LocoNet address input for every channel")
{
    std::string html = SetupFormRenderer::render(WebFormSubmission{});

    for (int channel = 1; channel <= 8; ++channel)
    {
        REQUIRE(html.find("name='t" + std::to_string(channel) + "_addr' type='number'") != std::string::npos);
    }
}

TEST_CASE("render pre-fills a saved LocoNet address and leaves unconfigured ones blank")
{
    WebFormSubmission values;
    values.turnouts[1].locoNetAddress = "41";

    std::string html = SetupFormRenderer::render(values);

    REQUIRE(html.find("name='t2_addr' type='number' min='0' max='2048' value='41'") != std::string::npos);
    REQUIRE(html.find("name='t1_addr' type='number' min='0' max='2048' value=''") != std::string::npos);
}
