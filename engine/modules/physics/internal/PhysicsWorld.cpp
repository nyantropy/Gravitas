#include "PhysicsWorld.h"

#include <cstddef>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <utility>
#include <variant>

#include "ShapeSweep.h"
#include "ColliderComponent.h"
#include "ColliderShape.h"
#include "PhysicsRaycast.h"
#include "WorldTransformComponent.h"

void PhysicsWorld::resolveBody(Body& body, const WorldTransformComponent& transform, const ColliderComponent& collider)
{
    body.transformVersion = transform.version;
    body.minimum          = glm::dvec3(std::numeric_limits<double>::max());
    body.maximum          = glm::dvec3(std::numeric_limits<double>::lowest());
    body.end              = body.first;
    for (const auto& shape : collider.shapes)
    {
        if (body.dynamic && std::holds_alternative<gts::physics::TriangleMesh>(shape.geometry))
            throw std::invalid_argument("Triangle mesh colliders require static bodies");
        gts::physics::ResolvedColliderShape resolved(shape, transform.matrix);
        body.minimum = glm::min(body.minimum, resolved.center - resolved.halfBounds);
        body.maximum = glm::max(body.maximum, resolved.center + resolved.halfBounds);
        if (body.end == shapes.size())
            shapes.push_back(std::move(resolved));
        else
            shapes[body.end] = std::move(resolved);
        ++body.end;
    }
}

CollisionEvent PhysicsWorld::contacts(std::size_t first, std::size_t second) const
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
            if (contact.hasSolidContact && contact.hasTriggerContact)
                return contact;
        }
    }
    return contact;
}

const std::vector<CollisionEvent>& PhysicsWorld::getCollisions() const
{
    return collisions;
}

std::optional<gts::physics::SweepHit> PhysicsWorld::sweep(const gts::physics::ColliderShape& shape,
                                                          const glm::mat4&                   world,
                                                          const glm::dvec3&                  displacement,
                                                          Entity                             ignore) const
{
    using namespace gts::physics;
    if (!std::holds_alternative<Sphere>(shape.geometry) && !std::holds_alternative<Capsule>(shape.geometry))
        throw std::invalid_argument("A sweep requires a sphere or capsule");
    return sweep(ResolvedColliderShape(shape, world), displacement, ignore);
}

std::optional<gts::physics::SweepHit> PhysicsWorld::sweep(const gts::physics::ResolvedColliderShape& shape,
                                                          const glm::dvec3&                          displacement,
                                                          Entity                                     ignore) const
{
    using namespace gts::physics;
    ShapeSweep sweep(shape, displacement);
    if (shape.role == ColliderRole::Trigger)
        return std::nullopt;

    std::optional<SweepHit> hit;
    for (const auto& body : bodies)
    {
        if (body.entity == ignore)
            continue;
        const auto entry = rayBoundsEntry(sweep.start.center,
                                          displacement,
                                          body.minimum - sweep.start.halfBounds,
                                          body.maximum + sweep.start.halfBounds);
        if (!entry || *entry > sweep.fraction)
            continue;

        for (std::size_t i = body.first; i < body.end; ++i)
        {
            if (!sweep.test(shapes[i]))
                continue;
            const auto& contact = *sweep.contact;
            hit                 = SweepHit{body.entity,
                                           i - body.first,
                                           sweep.fraction,
                                           contact.pointA,
                                           contact.normal,
                                           contact.penetrationDepth()};
        }
    }
    return hit;
}

void PhysicsWorld::printProfileAtInterval() const
{
    if (profileStats.frameIndex == 0 || (profileStats.frameIndex % 60u) != 0u)
        return;

    std::printf("[physics] frame=%llu sim=%llu debug=%llu entities=%zu physics=%zu colliders=%zu "
                "checks=%zu candidates=%zu collisions=%zu debugColliders=%zu debugSegments=%zu "
                "collection=%.3fms broad=%.3fms narrow=%.3fms debug=%.3fms\n",
                static_cast<unsigned long long>(profileStats.frameIndex),
                static_cast<unsigned long long>(profileStats.simulationUpdates),
                static_cast<unsigned long long>(profileStats.debugUpdates),
                profileStats.totalEntities,
                profileStats.physicsEntities,
                profileStats.colliderCount,
                profileStats.broadPhaseChecks,
                profileStats.broadPhaseCandidates,
                profileStats.collisionsDetected,
                profileStats.debugColliderCount,
                profileStats.debugSegmentCount,
                profileStats.collectionMs,
                profileStats.broadPhaseMs,
                profileStats.narrowPhaseMs,
                profileStats.debugRenderMs);
}
