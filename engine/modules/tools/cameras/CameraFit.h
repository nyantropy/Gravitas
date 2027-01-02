#pragma once

#include "GlmConfig.h"

namespace gts::tools
{
    struct EngineToolOrbitCameraState;
    inline constexpr float PreviewFov = glm::radians(54.f);
    inline constexpr float PreviewNear = .01f;

    struct CameraFit
    {
        glm::vec3 centre;
        glm::mat3 halfAxes;

        float distance(glm::vec3 forward, glm::vec3 up, float fov, float aspect, float nearClip) const;
        void frameOrbit(EngineToolOrbitCameraState& camera, float aspect, float minimum = 0) const;
    };
} // namespace gts::tools
