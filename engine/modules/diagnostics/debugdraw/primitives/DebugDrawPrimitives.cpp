#include "DebugDrawPrimitives.h"
#include "DebugDrawBatchPrimitives.h"
#include "ActiveCameraViewStateComponent.h"
#include "BoundsComponent.h"
#include "ECSWorld.h"
#include "TransformMatrixHelpers.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <span>

namespace gts::debugdraw
{
    void clear(ECSWorld& world)
    {
        DebugDrawQueueComponent& queue = ensureQueue(world);
        queue.clear();
    }

    void line(ECSWorld& world, const glm::vec3& start, const glm::vec3& end, DebugDrawColor color, float thickness)
    {
        DebugDrawQueueComponent& queue = ensureQueue(world);
        line(queue, start, end, color, thickness);
    }

    void bounds(ECSWorld&              world,
                const glm::mat4&       model,
                const BoundsComponent& localBounds,
                DebugDrawColor         color,
                float                  thickness)
    {
        DebugDrawQueueComponent& queue = ensureQueue(world);
        bounds(queue, model, localBounds, color, thickness);
    }

    void basis(ECSWorld& world, const glm::mat4& worldMatrix, float length, float thickness, bool localSpace)
    {
        const glm::mat3 axes   = localSpace ? glm::mat3(worldMatrix) : glm::mat3(1.0f);
        const glm::vec3 origin = gts::transform::worldPositionFromMatrix(worldMatrix);
        line(world, origin, origin + glm::normalize(axes[0]) * length, DebugDrawColor::Red, thickness);
        line(world, origin, origin + glm::normalize(axes[1]) * length, DebugDrawColor::Green, thickness);
        line(world, origin, origin + glm::normalize(axes[2]) * length, DebugDrawColor::Blue, thickness);
    }

    void ray(ECSWorld&        world,
             const glm::vec3& origin,
             const glm::vec3& direction,
             float            length,
             DebugDrawColor   color,
             float            thickness)
    {
        const float dirLength = glm::length(direction);
        if (dirLength <= 0.0001f)
            return;

        line(world, origin, origin + direction / dirLength * length, color, thickness);
    }

    void frustumFromViewProj(ECSWorld& world, const glm::mat4& viewProjMatrix, DebugDrawColor color, float thickness)
    {
        const glm::mat4          inverseViewProj = glm::inverse(viewProjMatrix);
        std::array<glm::vec3, 8> corners{};
        size_t                   index = 0;
        for (float z : {0.0f, 1.0f})
        {
            for (float y : {-1.0f, 1.0f})
            {
                for (float x : {-1.0f, 1.0f})
                {
                    glm::vec4 point = inverseViewProj * glm::vec4(x, y, z, 1.0f);
                    if (std::abs(point.w) <= 0.00001f)
                        return;
                    corners[index++] = glm::vec3(point / point.w);
                }
            }
        }

        constexpr std::array<std::array<int, 2>, 12> edges{{{{0, 1}},
                                                            {{1, 3}},
                                                            {{3, 2}},
                                                            {{2, 0}},
                                                            {{4, 5}},
                                                            {{5, 7}},
                                                            {{7, 6}},
                                                            {{6, 4}},
                                                            {{0, 4}},
                                                            {{1, 5}},
                                                            {{2, 6}},
                                                            {{3, 7}}}};
        for (const auto& edge : edges)
            line(world, corners[static_cast<size_t>(edge[0])], corners[static_cast<size_t>(edge[1])], color, thickness);
    }

    void frustum(ECSWorld& world, const ActiveCameraViewStateComponent& camera, DebugDrawColor color, float thickness)
    {
        if (!camera.valid)
            return;

        frustumFromViewProj(world, camera.viewProjMatrix, color, thickness);
    }
} // namespace gts::debugdraw
