#pragma once

#include <variant>

#include "GlmConfig.h"

namespace gts::physics
{
    struct Box
    {
        glm::vec3 size{1.0f};
    };

    struct Sphere
    {
        float radius = 0.5f;
    };

    struct Capsule
    {
        float radius = 0.5f;
        float height = 2.0f; // Tip to tip along local Y, including both caps.
    };

    enum class ColliderRole
    {
        Solid,
        Trigger
    };

    struct ColliderShape
    {
        std::variant<Box, Sphere, Capsule> geometry;
        ColliderRole                       role = ColliderRole::Solid;
        glm::vec3                          position{0.0f};
        glm::vec3                          rotation{0.0f};

        void validate() const;
    };
} // namespace gts::physics
