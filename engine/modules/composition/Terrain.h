#pragma once

#include <vector>
#include "Entity.h"
class ECSWorld;
struct DynamicMeshComponent;
#include "GlmConfig.h"

namespace gts::scene
{
    enum class TerrainTool
    {
        Off,
        Raise,
        Lower,
        Smooth,
        Flatten,
        Restore,
        Paint
    };

    struct TerrainBrush
    {
        glm::vec3   color{0.25f, 0.4f, 0.2f};
        TerrainTool tool     = TerrainTool::Off;
        float       radius   = 0.75f;
        float       strength = 0.25f;
        float       falloff  = 0.8f;
        float       level    = 0;
        float       border   = 0;
    };

    struct Terrain
    {
        glm::vec3              tint{1};
        std::vector<glm::vec3> colors;
        glm::vec2              size{8.0f};
        glm::ivec2             cells{64};
        std::vector<float>     heights = std::vector<float>(65 * 65);

        void                 validate() const;
        float                heightAt(glm::vec2 local) const;
        bool                 stamp(glm::vec2 centre, const TerrainBrush& brush);
        void                 resample(glm::ivec2 resolution);
        DynamicMeshComponent geometry() const;
        bool                 operator==(const Terrain&) const = default;
        void                 apply(ECSWorld& world, Entity entity, Entity parent) const;
    };
} // namespace gts::scene
