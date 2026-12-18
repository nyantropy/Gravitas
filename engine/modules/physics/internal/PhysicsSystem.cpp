#include "PhysicsSystem.h"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <vector>

#include "ECSWorld.h"
#include "EcsSimulationContext.h"
#include "PhysicsWorld.h"
#include "PhysicsBodyComponent.h"
#include "SphereColliderComponent.h"
#include "TransformMatrixHelpers.h"
#include "TransformWorldResolver.h"
#include "WorldTransformComponent.h"

PhysicsSystem::PhysicsSystem(PhysicsWorld& physicsWorld) : physicsWorld(physicsWorld) {}

void PhysicsSystem::update(const EcsSimulationContext& ctx)
{
    using Clock = std::chrono::steady_clock;

    physicsWorld.collisions.clear();
    ++physicsWorld.profileStats.frameIndex;
    ++physicsWorld.profileStats.simulationUpdates;
    gts::transform::TransformWorldResolver transformResolver;
    transformResolver.resolve(ctx.world);

    PhysicsWorld::ProfileStats stats = physicsWorld.profileStats;
    stats.totalEntities              = ctx.world.getEntityCount();

    struct SphereCollider
    {
        Entity    entity;
        glm::vec3 position;
        float     radius;
        bool      dynamic;
    };
    const auto collectionStart = Clock::now();
    const auto entities =
        ctx.world.getAllEntitiesWith<WorldTransformComponent, PhysicsBodyComponent, SphereColliderComponent>();
    std::vector<SphereCollider> colliders;
    colliders.reserve(entities.size());
    for (const Entity entity : entities)
    {
        const auto& transform = ctx.world.getComponent<WorldTransformComponent>(entity);
        const auto& body      = ctx.world.getComponent<PhysicsBodyComponent>(entity);
        const auto& collider  = ctx.world.getComponent<SphereColliderComponent>(entity);
        colliders.push_back(
            {entity, gts::transform::worldPositionFromMatrix(transform.matrix), collider.radius, body.dynamic});
    }
    const auto collectionEnd = Clock::now();
    stats.physicsEntities    = colliders.size();
    stats.colliderCount      = colliders.size();
    stats.collectionMs       = std::chrono::duration<double, std::milli>(collectionEnd - collectionStart).count();

    struct CandidatePair
    {
        Entity    a;
        Entity    b;
        glm::vec3 delta;
        float     combinedRadius;
    };
    std::vector<CandidatePair> candidatePairs;
    candidatePairs.reserve(colliders.size() > 1 ? (colliders.size() * (colliders.size() - 1)) / 2 : 0);

    const auto broadStart = Clock::now();
    for (std::size_t i = 0; i < colliders.size(); ++i)
    {
        const auto& a = colliders[i];
        for (std::size_t j = i + 1; j < colliders.size(); ++j)
        {
            ++stats.broadPhaseChecks;
            const auto& b = colliders[j];
            if (!a.dynamic && !b.dynamic)
                continue;

            const float     combinedRadius = a.radius + b.radius;
            const glm::vec3 delta          = b.position - a.position;

            // Broad phase: reject obvious misses using per-axis overlap.
            if (std::abs(delta.x) > combinedRadius)
                continue;
            if (std::abs(delta.y) > combinedRadius)
                continue;
            if (std::abs(delta.z) > combinedRadius)
                continue;
            candidatePairs.push_back({a.entity, b.entity, delta, combinedRadius});
        }
    }
    const auto broadEnd        = Clock::now();
    stats.broadPhaseCandidates = candidatePairs.size();
    stats.broadPhaseMs         = std::chrono::duration<double, std::milli>(broadEnd - broadStart).count();

    const auto narrowStart = Clock::now();
    for (const auto& pair : candidatePairs)
    {
        const float distanceSquared = glm::dot(pair.delta, pair.delta);
        if (distanceSquared > pair.combinedRadius * pair.combinedRadius)
            continue;

        physicsWorld.collisions.push_back({pair.a, pair.b});
    }
    const auto narrowEnd     = Clock::now();
    stats.collisionsDetected = physicsWorld.collisions.size();
    stats.narrowPhaseMs      = std::chrono::duration<double, std::milli>(narrowEnd - narrowStart).count();

    physicsWorld.profileStats = stats;
    physicsWorld.printProfileAtInterval();
}
