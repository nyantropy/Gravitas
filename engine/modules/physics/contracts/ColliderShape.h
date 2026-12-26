#pragma once

#include <variant>

#include "GlmConfig.h"
#include "TriangleMesh.h"

struct TransformComponent;

namespace gts::physics
{
    struct Box
    {
        glm::vec3 size{1.0f};

        bool operator==(const Box&) const = default;
    };

    struct Sphere
    {
        float radius = 0.5f;

        bool operator==(const Sphere&) const = default;
    };

    struct Capsule
    {
        float radius = 0.5f;
        float height = 2.0f; // Tip to tip along local Y, including both caps.

        bool operator==(const Capsule&) const = default;
    };

    enum class ColliderRole
    {
        Solid,
        Trigger
    };

    struct ColliderShape
    {
        std::variant<Box, Sphere, Capsule, TriangleMesh> geometry;
        ColliderRole                                     role = ColliderRole::Solid;
        glm::vec3                                        position{0.0f};
        glm::vec3                                        rotation{0.0f};

        TransformComponent localBoundsTransform() const;
        void               resizeAxis(int axis, float length);
        void               fitToBounds(const glm::vec3& minimum, const glm::vec3& maximum);
        void               validate() const;
        void               validatePlacement(const glm::mat4& world) const;

        bool operator==(const ColliderShape&) const = default;
    };
} // namespace gts::physics
