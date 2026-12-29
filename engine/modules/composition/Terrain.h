#pragma once

#include <vector>
#include "DynamicMeshComponent.h"
#include "GlmConfig.h"

namespace gts::scene
{
    struct Terrain
    {
        glm::vec2          size{8.0f};
        glm::ivec2         cells{64};
        std::vector<float> heights = std::vector<float>(65 * 65);

        void                 validate() const;
        void                 resample(glm::ivec2 resolution);
        DynamicMeshComponent geometry() const;
        bool                 operator==(const Terrain&) const = default;
        void                 apply(ECSWorld& world, Entity entity, Entity parent) const;
    };
} // namespace gts::scene
