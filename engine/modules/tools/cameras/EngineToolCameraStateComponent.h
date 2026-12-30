#pragma once

#include <limits>
#include <optional>
#include "GlmConfig.h"

#include "Entity.h"

namespace gts::tools
{
    struct ToolCameraPose
    {
        glm::vec3 position;
        glm::vec3 target;
    };

    struct EngineToolCameraStateComponent
    {
        std::optional<ToolCameraPose> resume;
        bool   active = false;
        Entity toolCameraEntity{std::numeric_limits<EntityId>::max()};
        Entity previousActiveCamera{std::numeric_limits<EntityId>::max()};
    };
} // namespace gts::tools
