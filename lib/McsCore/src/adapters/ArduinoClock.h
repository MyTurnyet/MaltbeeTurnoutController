#pragma once

#ifdef ARDUINO

#include <Arduino.h>

#include "domain/Instant.h"
#include "ports/Clock.h"

// Implements the shared mcs-core Clock port (used by the mcs-net links) and
// offers now() for this project's Instant-based code. Subtract Instants to
// measure elapsed time across the 32-bit millis() rollover.
class ArduinoClock final : public Clock
{
public:
    unsigned long nowMilliseconds() const override
    {
        return millis();
    }

    Instant now() const
    {
        return Instant(nowMilliseconds());
    }
};

#endif
