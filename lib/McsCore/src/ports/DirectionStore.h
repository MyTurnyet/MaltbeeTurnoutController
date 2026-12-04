#pragma once

#include <optional>

#include "domain/DirectionSnapshot.h"

enum class DirectionLoadStatus
{
    Loaded,
    Missing,
    Corrupt,
    ReadError
};

struct DirectionLoadResult
{
    DirectionLoadStatus status;
    std::optional<DirectionSnapshot> snapshot;
};

enum class DirectionWriteResult
{
    NotNeeded,
    Committed,
    Unchanged,
    Indeterminate
};

class DirectionStore
{
public:
    virtual ~DirectionStore() = default;
    virtual DirectionLoadResult load() = 0;
    // Unchanged means no commit took place. A failed or ambiguous commit may
    // leave old or new data readable, so an implementation must report it as
    // Indeterminate even if a read immediately returns one of the records.
    virtual DirectionWriteResult save(const DirectionSnapshot& snapshot) = 0;
};
