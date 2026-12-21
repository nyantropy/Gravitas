#pragma once
#include "GlmConfig.h"
#include "MaterialTypes.h"
struct VulkanSceneMaterialPushConstants
{
    // x = vertex-color-only, y = material feature flags.
    glm::ivec4 materialFlags = {0, 0, 0, 0};
    // Shared material base-color factor.
    // x = metallic, y = roughness, z = normalScale, w = AO strength.
    // xyz = emissive factor, w = emissive strength.
    MaterialGpuParameters parameters{};

    bool operator==(const VulkanSceneMaterialPushConstants&) const = default;
};
