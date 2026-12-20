#pragma once

#include <algorithm>
#include <cmath>

#include "GlmConfig.h"

#include "EngineToolInputCaptureComponent.h"

namespace gts::tools
{
    struct EngineToolOrbitCameraState
    {
        bool initialized = false;

        glm::vec3 target      = {0.0f, 0.0f, 0.0f};
        float     yaw         = 0.0f;
        float     pitch       = glm::radians(18.0f);
        float     distance    = 4.0f;
        float     minDistance = 0.25f;
        float     maxDistance = 80.0f;
    };

    bool viewportAcceptsCameraInput(const EngineToolInputCaptureComponent& capture);

    void resetOrbitCamera(
        EngineToolOrbitCameraState& state, glm::vec3 position, glm::vec3 target, float minDistance, float maxDistance);

    glm::vec3 orbitCameraPosition(const EngineToolOrbitCameraState& state);

    bool applyOrbitCameraInput(EngineToolOrbitCameraState&            state,
                               const EngineToolInputCaptureComponent& capture,
                               bool                                   primaryDragOrbits);
} // namespace gts::tools
