#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include "ArchetypeColumn.h"
#include "ComponentSignature.h"
#include "Entity.h"

struct Archetype
{
    ComponentSignature  signature{};
    std::vector<Entity> entities;
    // The signature bit is also the column index. Only populated bits own storage.
    std::vector<std::unique_ptr<IArchetypeColumn>> columns;
};

struct EntityLocation
{
    static constexpr uint32_t InvalidIndex = std::numeric_limits<uint32_t>::max();

    ComponentSignature signature{};
    uint32_t           archetypeIndex = InvalidIndex;
    uint32_t           rowIndex       = InvalidIndex;

    bool isAssigned() const;
};
