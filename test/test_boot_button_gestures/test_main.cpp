#define CATCH_CONFIG_MAIN
#include <catch2/catch_test_macros.hpp>

#include <cstdint>

#include "domain/BootButtonGestures.h"

TEST_CASE("One BOOT observation classifies a short press on release only")
{
    BootButtonGestures button;

    REQUIRE(button.observe(Level::Low, Instant(0)) == BootButtonGesture::None);
    REQUIRE(button.observe(Level::High, Instant(100)) == BootButtonGesture::Identify);
    REQUIRE(button.observe(Level::High, Instant(101)) == BootButtonGesture::None);
    REQUIRE(button.observe(Level::Low, Instant(200)) == BootButtonGesture::None);
    REQUIRE(button.observe(Level::High, Instant(249)) == BootButtonGesture::None);
}

TEST_CASE("BOOT releases a continuously observed long hold into wireless setup")
{
    BootButtonGestures button;
    for (uint32_t time = 0; time <= 3000; time += 500)
    {
        REQUIRE(button.observe(Level::Low, Instant(time)) == BootButtonGesture::None);
    }

    REQUIRE(button.observe(Level::High, Instant(3200)) == BootButtonGesture::WirelessSetup);
    REQUIRE(button.observe(Level::High, Instant(3210)) == BootButtonGesture::None);
}

TEST_CASE("A stalled loop can classify neither a long hold nor an identify gesture")
{
    BootButtonGestures button;

    button.observe(Level::Low, Instant(0));
    REQUIRE(button.observe(Level::High, Instant(5100)) == BootButtonGesture::None);
    button.observe(Level::Low, Instant(5200));
    REQUIRE(button.observe(Level::Low, Instant(5900)) == BootButtonGesture::None);
    REQUIRE(button.observe(Level::High, Instant(6000)) == BootButtonGesture::None);
    button.observe(Level::Low, Instant(6100));
    REQUIRE(button.observe(Level::High, Instant(6200)) == BootButtonGesture::Identify);
}

TEST_CASE("Medium BOOT presses are not an identify request or a long hold")
{
    BootButtonGestures button;
    for (uint32_t time = 0; time <= 2000; time += 100)
    {
        button.observe(Level::Low, Instant(time));
    }

    REQUIRE(button.observe(Level::High, Instant(2100)) == BootButtonGesture::None);
}

TEST_CASE("BOOT sampling and duration survive the clock rollover")
{
    BootButtonGestures button;

    button.observe(Level::Low, Instant(UINT32_MAX - 59));
    REQUIRE(button.observe(Level::High, Instant(40)) == BootButtonGesture::Identify);

    BootButtonGestures stalled;
    stalled.observe(Level::Low, Instant(UINT32_MAX - 10));
    REQUIRE(stalled.observe(Level::High, Instant(800)) == BootButtonGesture::None);
}
