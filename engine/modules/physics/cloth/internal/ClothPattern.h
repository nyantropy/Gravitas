#pragma once

#include <cstdint>
#include <vector>

#include "ClothComponent.h"
#include "GtsModelHandle.h"
#include "GlmConfig.h"

namespace gts::physics
{
    struct ClothContactSphere
    {
        uint32_t  node;
        glm::vec3 center;
        float     radius;
    };

    struct GarmentPattern
    {
        assets::ClothSettings           settings;
        uint32_t                        hierarchyUse;
        std::vector<ClothContactSphere> spheres;
        std::vector<ClothDistance>      stretch;
        std::vector<ClothDistance>      bend;
    };

    struct ClothPattern
    {
        GtsModelHandle              model;
        std::vector<GarmentPattern> garments;
    };
} // namespace gts::physics
