#pragma once

#ifdef ARDUINO

#include <Arduino.h>

#include <functional>
#include <utility>

#include "ports/DigitalOutput.h"
#include "domain/Level.h"

class EspDigitalOutput : public DigitalOutput
{
public:
    explicit EspDigitalOutput(int pin, std::function<void(Level)> onWrite = {})
        : pin_(pin), onWrite_(std::move(onWrite))
    {
        if (pin_ >= 0)
        {
            pinMode(pin_, OUTPUT);
        }
    }

    void write(Level level) override
    {
        if (pin_ >= 0)
        {
            digitalWrite(pin_, level == Level::High ? HIGH : LOW);
            if (onWrite_)
            {
                onWrite_(level);
            }
        }
    }

private:
    int pin_;
    std::function<void(Level)> onWrite_;
};

#endif
