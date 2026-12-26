#include "PhysicsDebugRenderer.h"
#include "PhysicsControllerContext.h"

#include <chrono>
#include <cstddef>

#include "ColliderComponent.h"
#include "DebugDrawBatchPrimitives.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "PhysicsDiagnostics.h"
#include "WorldTransformComponent.h"

namespace
{
    constexpr float                          LineThickness = 0.030f;
    constexpr gts::debugdraw::DebugDrawColor ColliderColor = gts::debugdraw::DebugDrawColor::Cyan;
} // namespace

void PhysicsDebugRenderer::update(const EcsControllerContext& ctx)
{
    using Clock           = std::chrono::steady_clock;
    const auto debugStart = Clock::now();

    auto&       queue         = gts::debugdraw::ensureQueue(ctx.world);
    std::size_t colliderCount = 0;
    lines.clear();
    ctx.world.forEachNonstructural<const WorldTransformComponent, const ColliderComponent>(
        [&](Entity, const WorldTransformComponent& transform, const ColliderComponent& collider)
        {
            colliderCount += collider.shapes.size();
            for (const auto& shape : collider.shapes)
                gts::physics::appendColliderOutline(shape, transform.matrix, lines);
        });

    for (const auto& line : lines)
        gts::debugdraw::line(queue, line.start, line.end, ColliderColor, LineThickness);

    if (auto* physics = gts::physics::controllerContext(ctx).physics)
    {
        const auto   debugEnd = Clock::now();
        const double debugMs  = std::chrono::duration<double, std::milli>(debugEnd - debugStart).count();
        gts::physics::recordPhysicsDebugProfile(*physics, colliderCount, lines.size(), debugMs);
    }
}
