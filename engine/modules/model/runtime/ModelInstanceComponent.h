#pragma once
#include <memory>
#include "GlmConfig.h"
#include "GtsModelInstance.h"

// Stable occurrence ownership across ECS archetype copies. No derived render state.
struct ModelInstanceComponent
{
    std::shared_ptr<GtsModelInstance> instance;
    glm::vec4                         tint{1.0f};
};
