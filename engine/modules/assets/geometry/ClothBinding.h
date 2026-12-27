#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "GlmConfig.h"

namespace gts::assets
{
    struct ClothSettings
    {
        bool  enabled = false;
        float gravity = 9.81f;
        float damping = 5.0f;
        // Compliance in millionths of a metre per newton for unit particle mass.
        float stretch     = 1.0f;
        float bend        = 80.0f;
        float attachment  = 150.0f;
        float thicknessMm = 0.0f;
        float friction    = 0.0f;

        bool operator==(const ClothSettings&) const = default;
    };

    struct ClothSphere
    {
        std::string bone;
        glm::vec3   center;
        float       radius;

        bool operator==(const ClothSphere&) const = default;
    };

    struct ClothCapsule
    {
        std::string bone;
        glm::vec3   start;
        glm::vec3   end;
        float       radius;

        bool operator==(const ClothCapsule&) const = default;
    };

    struct ClothBinding
    {
        std::string simulationNode;
        std::string garmentNode;
        ClothSettings            settings;
        std::vector<ClothSphere> spheres;
        std::vector<ClothCapsule> capsules;
        int32_t                   layer = 0;

        bool operator==(const ClothBinding&) const = default;
    };
} // namespace gts::assets
