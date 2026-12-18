#pragma once
#include <cstdint>
#include <limits>

#include "EntityTypes.h"

struct Entity
{
    EntityId id;

    bool operator==(const Entity& other) const = default;

    bool operator!=(const Entity& other) const = default;
};

inline constexpr Entity INVALID_ENTITY = Entity{std::numeric_limits<EntityId>::max()};
