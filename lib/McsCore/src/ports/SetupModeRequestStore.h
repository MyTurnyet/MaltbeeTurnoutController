#pragma once

enum class SetupModeRequest
{
    None,
    Requested,
    StorageError
};

class SetupModeRequestStore
{
public:
    virtual ~SetupModeRequestStore() = default;
    virtual bool requestOnNextBoot() = 0;
    virtual SetupModeRequest consumeRequest() = 0;
};
