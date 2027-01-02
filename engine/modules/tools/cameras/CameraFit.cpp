#include "CameraFit.h"

#include <algorithm>
#include <cmath>
#include "EngineToolViewportCameraControl.h"

namespace gts::tools
{
    float CameraFit::distance(glm::vec3 forward, glm::vec3 up, float fov, float aspect, float nearClip) const
    {
        const auto right = glm::normalize(glm::cross(forward, up));
        up               = glm::cross(right, forward);
        // Keep five percent of each viewport edge clear for selection guides.
        const float vertical   = std::tan(.5f * fov) * .9f;
        const float horizontal = vertical * aspect;
        float       required   = nearClip;
        for (float x : {-1.f, 1.f})
            for (float y : {-1.f, 1.f})
                for (float z : {-1.f, 1.f})
                {
                    const auto  offset = halfAxes * glm::vec3{x, y, z};
                    const float depth  = std::max({nearClip,
                                                   std::abs(glm::dot(right, offset)) / horizontal,
                                                   std::abs(glm::dot(up, offset)) / vertical});
                    required           = std::max(required, depth - glm::dot(forward, offset));
                }
        return required;
    }

    void CameraFit::frameOrbit(EngineToolOrbitCameraState& camera, float aspect, float minimum) const
    {
        const auto forward = camera.initialized ? glm::normalize(camera.target - orbitCameraPosition(camera))
                                                : glm::normalize(glm::vec3(-.88f, -.42f, -1.08f));
        const auto fit     = std::max(minimum, distance(forward, {0, 1, 0}, PreviewFov, aspect, PreviewNear));
        resetOrbitCamera(camera, centre - forward * fit, centre, camera.minDistance, std::max(camera.maxDistance, fit));
    }
} // namespace gts::tools
