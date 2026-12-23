#pragma once

#include <limits>
#include <optional>

#include "Entity.h"
#include "GlmConfig.h"

enum class ViewportClip
{
    Frustum,
    DepthOnly
};

// Engine-owned read-only frame state for the currently active camera.
// Application/UI systems may consume this to project world-space data without
// depending on renderer GPU companion components.
struct ActiveCameraViewStateComponent
{
    Entity    activeCamera   = Entity{std::numeric_limits<EntityId>::max()};
    glm::mat4 viewMatrix     = glm::mat4(1.0f);
    glm::mat4 projMatrix     = glm::mat4(1.0f);
    glm::mat4 viewProjMatrix = glm::mat4(1.0f);
    bool      valid          = false;

    // Normalized viewport coordinates, with (0, 0) at the top left.
    std::optional<glm::vec2> projectToViewport(const glm::vec3& worldPosition,
                                               ViewportClip     clip = ViewportClip::Frustum) const;
};
