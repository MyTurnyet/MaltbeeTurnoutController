#pragma once

#include "domain/Level.h"
#include "ports/DigitalOutput.h"

// Owns the intent "the TB6612 bridges are enabled". The STBY net ties all four
// driver modules together and has a pull-down, so the bridges stay off until
// something asserts it. Nothing is written on construction: the composition
// root decides the opening state explicitly.
class MotorDriverEnable
{
public:
    explicit MotorDriverEnable(DigitalOutput& standby) : standby_(standby)
    {
    }

    void enable()
    {
        standby_.write(Level::High);
    }

    void disable()
    {
        standby_.write(Level::Low);
    }

private:
    DigitalOutput& standby_;
};
