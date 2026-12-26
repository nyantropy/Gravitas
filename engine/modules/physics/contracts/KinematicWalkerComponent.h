#pragma once

#include "GlmConfig.h"

struct KinematicWalkerComponent
{
    glm::vec2 desiredVelocity{0.0f}; // World XZ, in metres per second.

    // Fixed-step results, including any correction for initial penetration.
    glm::vec3 actualVelocity{0.0f};
    bool      stuck = false;
};
