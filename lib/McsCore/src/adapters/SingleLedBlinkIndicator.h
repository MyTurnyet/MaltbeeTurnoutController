#pragma once

#include "ports/BootModeIndicator.h"
#include "ports/DigitalOutput.h"
#include "ports/Clock.h"
#include "domain/SteadyBlinker.h"
#include "domain/Instant.h"

class SingleLedBlinkIndicator : public BootModeIndicator
{
public:
    SingleLedBlinkIndicator(DigitalOutput& led, Clock& clock, Duration halfPeriod)
        : led_(led), clock_(clock), blinker_(halfPeriod)
    {
    }

    void show(BootMode mode) override
    {
        active_ = (mode == BootMode::WirelessSetup);
        if (!active_)
        {
            led_.write(Level::Low);
        }
    }

    void update() override
    {
        if (active_)
        {
            led_.write(blinker_.levelAt(clock_.now() - Instant(0)));
        }
    }

private:
    DigitalOutput& led_;
    Clock& clock_;
    SteadyBlinker blinker_;
    bool active_ = false;
};
