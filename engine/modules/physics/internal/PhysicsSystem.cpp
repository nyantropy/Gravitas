#include "PhysicsSystem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <variant>

#include "ColliderComponent.h"
#include "ColliderShape.h"
#include "CollisionEvent.h"
#include "ECSWorld.h"
#include "EcsSimulationContext.h"
#include "Entity.h"
#include "GlmConfig.h"
#include "HierarchyComponent.h"
#include "KinematicWalkerComponent.h"
#include "KinematicWalking.h"
#include "PhysicsBodyComponent.h"
#include "PhysicsWorld.h"
#include "ResolvedColliderShape.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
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

                    auto& resolved   = bodies.emplace_back();
                    resolved.entity  = entity;
                    resolved.dynamic = body.dynamic;
                    resolved.first   = shapes.size();
                    physicsWorld.resolveBody(resolved, transform, collider);
                });

        Entity walker = INVALID_ENTITY;
        ctx.world.forEachNonstructural<const KinematicWalkerComponent>(
            [&](Entity entity, const KinematicWalkerComponent&)
            {
                if (walker != INVALID_ENTITY)
                    throw std::invalid_argument("Physics supports one kinematic walker per scene");
                walker = entity;
            });
        if (walker != INVALID_ENTITY)
        {
            using namespace gts::physics;
            const auto body = std::ranges::find(bodies, walker, &PhysicsWorld::Body::entity);
            if (body == bodies.end() || !body->dynamic || body->end != body->first + 1 ||
                !ctx.world.hasComponent<TransformComponent>(walker))
                throw std::invalid_argument("A walker requires a transform and one dynamic capsule");
            if (ctx.world.hasComponent<HierarchyComponent>(walker) &&
                ctx.world.getComponent<HierarchyComponent>(walker).parent != INVALID_ENTITY)
                throw std::invalid_argument("A walker requires a root transform");

            const auto& capsule = shapes[body->first];
            const auto& shape   = ctx.world.getComponent<ColliderComponent>(walker).shapes.front();
            if (capsule.role != ColliderRole::Solid || !std::holds_alternative<Capsule>(shape.geometry))
                throw std::invalid_argument("A walker requires a solid capsule");

            if (!std::isfinite(ctx.dt) || ctx.dt <= 0.0f)
                throw std::invalid_argument("Walking requires a finite positive timestep");
            auto&      motion       = ctx.world.getComponent<KinematicWalkerComponent>(walker);
            auto&      transform    = ctx.world.getComponent<TransformComponent>(walker);
            const auto desired      = motion.desiredVelocity;
            const auto displacement = glm::dvec3(desired.x, 0.0, desired.y) * static_cast<double>(ctx.dt);
            const auto position     = walkCapsule(physicsWorld, walker, capsule, transform.position, displacement);
            const auto velocity     = position ? (*position - transform.position) / ctx.dt : glm::vec3(0.0f);
            if (glm::any(glm::isnan(velocity)) || glm::any(glm::isinf(velocity)))
                throw std::overflow_error("Walker movement exceeds the transform or velocity range");

            motion.stuck          = !position;
            motion.actualVelocity = velocity;
            if (position && *position != transform.position)
            {
                transform.position = *position;
                gts::transform::markDirty(ctx.world, walker);
                transformResolver.resolve(ctx.world);

                // Reuse the collected shapes except where the walker or its
                // descendants just published a new world transform.
                for (auto& moved : bodies)
                {
                    const auto& pose = ctx.world.getComponent<WorldTransformComponent>(moved.entity);
                    if (pose.version != moved.transformVersion)
                        physicsWorld.resolveBody(moved, pose, ctx.world.getComponent<ColliderComponent>(moved.entity));
                }
            }
        }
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
