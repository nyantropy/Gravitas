#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "ClothComponent.h"
#include "GtsModelHandle.h"
#include "GlmConfig.h"
#include "TriangleMeshData.h"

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
        std::optional<TriangleMeshData> mesh;
        std::size_t                     innerCount = 0;
    };

    struct ClothPattern
    {
        GtsModelHandle              model;
        std::vector<GarmentPattern> garments;
        std::vector<uint32_t>       solveOrder;
    };
} // namespace gts::physics
