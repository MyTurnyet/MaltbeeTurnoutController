#pragma once

#include <optional>

#include "domain/Instant.h"
#include "domain/Level.h"

enum class BootButtonGesture
{
    None,
    Identify,
    WirelessSetup
};

// Observe BOOT while the application is running. Holding it across an ESP32
// reset selects the ROM bootloader before the application can sample the pin.
class BootButtonGestures
{
public:
    BootButtonGesture observe(Level level, Instant now)
    {
        if (pressStart_ && now - lastSample_ > kMaximumSampleGap)
        {
            pressStart_.reset();
            // Continuity is unknown. Release the button before trying again.
            waitingForRelease_ = level == Level::Low;
        }
        lastSample_ = now;

        if (level == Level::Low)
        {
            if (!waitingForRelease_ && !pressStart_)
            {
                pressStart_ = now;
            }
            return BootButtonGesture::None;
        }

        waitingForRelease_ = false;
        if (!pressStart_)
        {
            return BootButtonGesture::None;
        }

        const Duration held = now - *pressStart_;
        pressStart_.reset();
        if (held >= kSetupHold)
        {
            return BootButtonGesture::WirelessSetup;
        }
        if (held >= kIdentifyMinimum && held <= kIdentifyMaximum)
        {
            return BootButtonGesture::Identify;
        }
        return BootButtonGesture::None;
    }

private:
    const Duration kIdentifyMinimum{50};
    const Duration kIdentifyMaximum{1500};
    const Duration kSetupHold{3000};
    const Duration kMaximumSampleGap{500};

    std::optional<Instant> pressStart_;
    Instant lastSample_{0};
    bool waitingForRelease_ = false;
};
