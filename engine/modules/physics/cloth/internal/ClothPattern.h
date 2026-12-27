#pragma once

#include <cstdint>
#include <vector>

#include "ClothComponent.h"
#include "GtsModelHandle.h"
#include "GlmConfig.h"

namespace gts::physics
{
    struct ClothContact
    {
        uint32_t  node;
        glm::vec3 start;
        glm::vec3 end;
        float     radius;
    };

    struct GarmentPattern
    {
        assets::ClothSettings           settings;
        uint32_t                        hierarchyUse;
        std::vector<ClothContact>       contacts;
        std::vector<ClothDistance>      stretch;
        std::vector<ClothDistance>      bend;
    };

    struct ClothPattern
    {
        GtsModelHandle              model;
        std::vector<GarmentPattern> garments;
    };
} // namespace gts::physics
