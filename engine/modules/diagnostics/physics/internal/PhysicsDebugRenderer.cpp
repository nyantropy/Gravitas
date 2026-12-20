#include "PhysicsDebugRenderer.h"
#include "PhysicsControllerContext.h"

#include <chrono>
#include <cmath>
#include <cstddef>

#include "DebugDrawBatchPrimitives.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "PhysicsDiagnostics.h"
#include "SphereColliderComponent.h"
#include "TransformMatrixHelpers.h"
#include "WorldTransformComponent.h"

namespace
{
    constexpr int                            SegmentsPerRing = 12;
    constexpr float                          LineThickness   = 0.030f;
    constexpr gts::debugdraw::DebugDrawColor ColliderColor   = gts::debugdraw::DebugDrawColor::Cyan;

    enum class RingPlane
    {
        XY,
        XZ,
        YZ
    };

    glm::vec3 ringPoint(const glm::vec3& center, float radius, float angle, RingPlane plane)
    {
        const float x = std::cos(angle) * radius;
        const float y = std::sin(angle) * radius;

        switch (plane)
        {
        case RingPlane::XY:
            return center + glm::vec3(x, y, 0.0f);
        case RingPlane::XZ:
            return center + glm::vec3(x, 0.0f, y);
        case RingPlane::YZ:
            return center + glm::vec3(0.0f, y, x);
        }

        return center;
    }

    size_t
    appendRing(gts::debugdraw::DebugDrawQueueComponent& queue, const glm::vec3& center, float radius, RingPlane plane)
    {
        if (radius <= 0.0001f)
            return 0;

        constexpr float TwoPi     = 6.28318530717958647692f;
        size_t          lineCount = 0;
        for (int i = 0; i < SegmentsPerRing; ++i)
        {
            const float a0 = TwoPi * static_cast<float>(i) / static_cast<float>(SegmentsPerRing);
            const float a1 = TwoPi * static_cast<float>(i + 1) / static_cast<float>(SegmentsPerRing);
            gts::debugdraw::line(queue,
                                 ringPoint(center, radius, a0, plane),
                                 ringPoint(center, radius, a1, plane),
                                 ColliderColor,
                                 LineThickness);
            ++lineCount;
        }
        return lineCount;
    }

} // namespace

PhysicsDebugRenderer::PhysicsDebugRenderer(bool enabled) : enabled(enabled) {}

void PhysicsDebugRenderer::update(const EcsControllerContext& ctx)
{
    if (!enabled)
        return;

    using Clock           = std::chrono::steady_clock;
    const auto debugStart = Clock::now();

    gts::debugdraw::DebugDrawQueueComponent& queue             = gts::debugdraw::ensureQueue(ctx.world);
    size_t                                   colliderCount     = 0;
    size_t                                   debugSegmentCount = 0;

    ctx.world.forEach<WorldTransformComponent, SphereColliderComponent>(
        [&](Entity, WorldTransformComponent& worldTransform, SphereColliderComponent& collider)
        {
            ++colliderCount;
            const glm::vec3 center = gts::transform::worldPositionFromMatrix(worldTransform.matrix);
            debugSegmentCount += appendRing(queue, center, collider.radius, RingPlane::XY) +
                                 appendRing(queue, center, collider.radius, RingPlane::XZ) +
                                 appendRing(queue, center, collider.radius, RingPlane::YZ);
        });

    if (auto* physics = gts::physics::controllerContext(ctx).physics)
    {
        const auto   debugEnd = Clock::now();
        const double debugMs  = std::chrono::duration<double, std::milli>(debugEnd - debugStart).count();
        gts::physics::recordPhysicsDebugProfile(*physics, colliderCount, debugSegmentCount, debugMs);
    }
}
