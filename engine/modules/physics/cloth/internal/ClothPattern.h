#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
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

    // Each particle and edge belongs to one incident face for contact enumeration.
    struct FaceFeatures
    {
        std::array<uint32_t, 3> particles{};
        uint32_t                particleCount = 0;
        std::array<size_t, 3>   edges{};
        uint32_t                edgeCount = 0;
    };

    struct GarmentPattern
    {
        TriangleMeshData                mesh;
        std::vector<FaceFeatures>       features;
        assets::ClothSettings           settings;
        uint32_t                        hierarchyUse;
        std::vector<ClothContact>       contacts;
        std::vector<ClothDistance>      stretch;
        std::vector<ClothDistance>      bend;
        bool                            innerSurface = false;
        std::size_t                     innerCount = 0;
    };

    struct ClothPattern
    {
        GtsModelHandle              model;
        std::vector<GarmentPattern> garments;
        std::vector<uint32_t>       solveOrder;
    };
} // namespace gts::physics
