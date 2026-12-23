#include "ActiveCameraViewStateComponent.h"

std::optional<glm::vec2> ActiveCameraViewStateComponent::projectToViewport(const glm::vec3& worldPosition,
                                                                           ViewportClip     clipping) const
{
    if (!valid)
        return std::nullopt;

    const glm::vec4 clip = viewProjMatrix * glm::vec4(worldPosition, 1.0f);
    if (clip.w <= 0.0f || clip.z < 0.0f || clip.z > clip.w)
        return std::nullopt;
    if (clipping == ViewportClip::Frustum && (glm::abs(clip.x) > clip.w || glm::abs(clip.y) > clip.w))
        return std::nullopt;

    // The renderer already inverted Y in the projection matrix.
    return glm::vec2(clip) * (0.5f / clip.w) + 0.5f;
}
