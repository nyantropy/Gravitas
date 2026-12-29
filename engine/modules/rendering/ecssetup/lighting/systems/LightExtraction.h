#pragma once

#include "GlmConfig.h"
#include "RenderSettings.h"
#include "LightingFrameData.h"
#include "RenderExtractionSnapshot.h"

class ECSWorld;

namespace gts::rendering
{
    LightingFrameData extractLightingFrameData(ECSWorld&               world,
                                               const glm::vec3&        activeCameraPosition,
                                               const FrustumPlanes&    frustum,
                                               const LightingSettings& settings);
}
