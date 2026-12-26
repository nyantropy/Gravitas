#pragma once

#include "GlmConfig.h"

namespace gts::physics
{
    enum class WalkerSupport
    {
        Unsupported,
        Walkable,
        Steep
    };
} // namespace gts::physics

struct KinematicWalkerComponent
{
    glm::vec2 desiredVelocity{0.0f}; // World XZ, in metres per second.

    // Fixed-step results, including any correction for initial penetration.
    glm::vec3                   actualVelocity{0.0f};
    bool                        stuck     = false;
    gts::physics::WalkerSupport support   = gts::physics::WalkerSupport::Unsupported;
    float                       fallSpeed = 0.0f; // Integrated downward speed, independent of steps and recovery.

    float maxStepHeight = 0.25f;               // Metres.
    float maxSlope      = glm::radians(45.0f); // Radians above horizontal.
};
