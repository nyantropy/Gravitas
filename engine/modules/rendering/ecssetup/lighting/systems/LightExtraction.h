#pragma once

#include "GlmConfig.h"
#include "LightingFrameData.h"

class ECSWorld;

namespace gts::rendering
{
    LightingFrameData extractLightingFrameData(ECSWorld& world, const glm::vec3& activeCameraPosition);
}
