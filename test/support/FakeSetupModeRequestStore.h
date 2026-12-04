#pragma once

#include "ports/SetupModeRequestStore.h"

class FakeSetupModeRequestStore : public SetupModeRequestStore
{
public:
    bool requestOnNextBoot() override
    {
        pending_ = true;
        return true;
    }

    SetupModeRequest consumeRequest() override
    {
        bool wasPending = pending_;
        pending_ = false;
        return wasPending ? SetupModeRequest::Requested : SetupModeRequest::None;
    }

private:
    bool pending_ = false;
};
