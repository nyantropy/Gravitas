#include "PhysicsSystem.h"

#include <chrono>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <variant>

#include "ColliderComponent.h"
#include "ColliderShape.h"
#include "CollisionEvent.h"
#include "ECSWorld.h"
#include "EcsSimulationContext.h"
#include "Entity.h"
#include "GlmConfig.h"
#include "PhysicsBodyComponent.h"
#include "PhysicsWorld.h"
#include "ResolvedColliderShape.h"
#include "TransformWorldResolver.h"
#include "WorldTransformComponent.h"

PhysicsSystem::PhysicsSystem(PhysicsWorld& physicsWorld) : physicsWorld(physicsWorld) {}

void PhysicsSystem::update(const EcsSimulationContext& ctx)
{
    using Clock = std::chrono::steady_clock;

    physicsWorld.collisions.clear();
    auto& bodies = physicsWorld.bodies;
    auto& shapes = physicsWorld.shapes;
    bodies.clear();
    shapes.clear();
    ++physicsWorld.profileStats.frameIndex;
    ++physicsWorld.profileStats.simulationUpdates;
    gts::transform::TransformWorldResolver transformResolver;
    transformResolver.resolve(ctx.world);

    PhysicsWorld::ProfileStats stats = physicsWorld.profileStats;
    stats.totalEntities              = ctx.world.getEntityCount();

    const auto collectionStart = Clock::now();
    try
    {
        ctx.world
            .forEachNonstructural<const WorldTransformComponent, const PhysicsBodyComponent, const ColliderComponent>(
                [&](Entity                         entity,
                    const WorldTransformComponent& transform,
                    const PhysicsBodyComponent&    body,
                    const ColliderComponent&       collider)
                {
                    if (collider.shapes.empty())
                        return;

                    const auto first = shapes.size();
                    glm::dvec3 minimum(std::numeric_limits<double>::max());
                    glm::dvec3 maximum(std::numeric_limits<double>::lowest());
                    for (const auto& shape : collider.shapes)
                    {
                        if (body.dynamic && std::holds_alternative<gts::physics::TriangleMesh>(shape.geometry))
                            throw std::invalid_argument("Triangle mesh colliders require static bodies");
                        const auto& resolved = shapes.emplace_back(shape, transform.matrix);
                        minimum              = glm::min(minimum, resolved.center - resolved.halfBounds);
                        maximum              = glm::max(maximum, resolved.center + resolved.halfBounds);
                    }
                    bodies.push_back({entity, body.dynamic, first, shapes.size(), minimum, maximum});
                });
    }
    catch (...)
    {
        // Queries must never see a partially resolved set of bodies.
        bodies.clear();
        shapes.clear();
        throw;
    }
    const auto collectionEnd = Clock::now();
    stats.physicsEntities    = bodies.size();
    stats.colliderCount      = shapes.size();
    stats.collectionMs       = std::chrono::duration<double, std::milli>(collectionEnd - collectionStart).count();

    candidates.clear();
    stats.broadPhaseChecks = 0;
    const auto broadStart  = Clock::now();
    for (std::size_t i = 0; i < bodies.size(); ++i)
    {
        const auto& a = bodies[i];
        for (std::size_t j = i + 1; j < bodies.size(); ++j)
        {
            ++stats.broadPhaseChecks;
            const auto& b = bodies[j];
            if (!a.dynamic && !b.dynamic)
                continue;

            // Broad phase: reject obvious misses using per-axis overlap.
            if (glm::any(glm::greaterThan(a.minimum, b.maximum)) || glm::any(glm::greaterThan(b.minimum, a.maximum)))
                continue;
            candidates.emplace_back(i, j);
        }
    }
    const auto broadEnd        = Clock::now();
    stats.broadPhaseCandidates = candidates.size();
    stats.broadPhaseMs         = std::chrono::duration<double, std::milli>(broadEnd - broadStart).count();

    const auto narrowStart = Clock::now();
    for (const auto& [first, second] : candidates)
    {
        const auto&    a = bodies[first];
        const auto&    b = bodies[second];
        CollisionEvent contact{a.entity, b.entity};
        for (auto i = a.first; i < a.end; ++i)
        {
            for (auto j = b.first; j < b.end; ++j)
            {
                const bool trigger  = shapes[i].role == gts::physics::ColliderRole::Trigger ||
                                      shapes[j].role == gts::physics::ColliderRole::Trigger;
                bool&      detected = trigger ? contact.hasTriggerContact : contact.hasSolidContact;
                if (!detected)
                    detected = shapes[i].overlaps(shapes[j]);
            }
        }
        if (contact.hasSolidContact || contact.hasTriggerContact)
            physicsWorld.collisions.push_back(contact);
    }
    const auto narrowEnd     = Clock::now();
    stats.collisionsDetected = physicsWorld.collisions.size();
    stats.narrowPhaseMs      = std::chrono::duration<double, std::milli>(narrowEnd - narrowStart).count();

    physicsWorld.profileStats = stats;
    physicsWorld.printProfileAtInterval();
}
