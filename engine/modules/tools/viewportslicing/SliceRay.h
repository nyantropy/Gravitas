#pragma once
#include "EngineToolRaycast.h"
namespace gts::tools
{
    std::optional<glm::vec2> visibleDistances(const ECSWorld& world, const EngineToolPickRay& ray);
    bool                     insideSlice(const ECSWorld& world, float height);
} // namespace gts::tools
