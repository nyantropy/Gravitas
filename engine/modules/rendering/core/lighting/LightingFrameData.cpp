#include "LightingFrameData.h"

namespace gts::rendering
{
    glm::vec4 LightingFrameData::pointShadowVolume(const uint32_t slot) const
    {
        const int32_t index = shadowPoints[slot];
        if (index < 0)
            return glm::vec4(0.0f);
        const auto& light = point[index];
        return {light.position, light.range};
    }

    LightingFrameData defaultLightingFrameData()
    {
        return LightingFrameData{};
    }
} // namespace gts::rendering
