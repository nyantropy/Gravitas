#pragma once

#include <limits>

#include "Entity.h"

namespace gts::tools
{
    struct EngineToolCameraStateComponent
    {
        bool   active = false;
        Entity toolCameraEntity{std::numeric_limits<EntityId>::max()};
        Entity previousActiveCamera{std::numeric_limits<EntityId>::max()};
    };
} // namespace gts::tools
