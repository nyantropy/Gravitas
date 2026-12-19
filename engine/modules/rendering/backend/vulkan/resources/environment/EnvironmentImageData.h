#pragma once
#include <cstdint>
#include <vector>
#include "GlmConfig.h"
namespace gts::vulkan
{
    enum class EnvironmentImageKind
    {
        Radiance,
        Irradiance,
        PrefilteredSpecular,
        BrdfLut
    };
    struct HdrEquirectangularImage
    {
        uint32_t               width  = 0;
        uint32_t               height = 0;
        std::vector<glm::vec4> pixels;
        glm::vec3              sampleDirection(const glm::vec3& direction) const;
    };
    // A null source produces black cubemaps. The BRDF lookup is source-independent.
    std::vector<float> generateEnvironmentImageData(const HdrEquirectangularImage* source,
                                                    EnvironmentImageKind           kind,
                                                    uint32_t                       baseSize,
                                                    uint32_t                       mipLevels);
} // namespace gts::vulkan
