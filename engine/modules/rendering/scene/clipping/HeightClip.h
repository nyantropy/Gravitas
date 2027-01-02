#pragma once
#include <optional>
#include "Entity.h"
#include "GlmConfig.h"
class ECSWorld;
namespace gts::rendering
{
    void      setHeightClip(ECSWorld& world, Entity camera, std::optional<glm::vec2> interval);
    glm::vec2 activeHeightClip(const ECSWorld& world);
} // namespace gts::rendering
