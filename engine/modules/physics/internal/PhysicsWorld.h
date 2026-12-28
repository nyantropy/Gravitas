#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "CapsuleSweepHit.h"
#include "CollisionEvent.h"
#include "Entity.h"
#include "GlmConfig.h"
#include "IGtsPhysicsModule.h"
#include "PhysicsDiagnostics.h"
#include "ResolvedColliderShape.h"

struct ColliderComponent;
struct WorldTransformComponent;

class PhysicsWorld final : public IGtsPhysicsModule
{
    public:
    const std::vector<CollisionEvent>&           getCollisions() const override;
    std::optional<gts::physics::CapsuleSweepHit> sweepCapsule(const gts::physics::ColliderShape& capsule,
                                                              const glm::mat4&                   world,
                                                              const glm::dvec3&                  displacement,
                                                              Entity                             ignore) const override;

    std::optional<gts::physics::CapsuleSweepHit> sweepCapsule(const gts::physics::ResolvedColliderShape& capsule,
                                                              const glm::dvec3&                          displacement,
                                                              Entity                                     ignore) const;

    CollisionEvent contacts(std::size_t first, std::size_t second) const;

    private:
    friend class PhysicsSystem;
    friend void gts::physics::recordPhysicsDebugProfile(IGtsPhysicsModule&, std::size_t, std::size_t, double);

    struct Body
    {
        Entity      entity;
        bool        dynamic;
        std::size_t first;
        std::size_t end;
        uint32_t    transformVersion;
        glm::dvec3  minimum;
        glm::dvec3  maximum;
    };

    struct ProfileStats
    {
        uint64_t frameIndex           = 0;
        uint64_t simulationUpdates    = 0;
        uint64_t debugUpdates         = 0;
        size_t   totalEntities        = 0;
        size_t   physicsEntities      = 0;
        size_t   colliderCount        = 0;
        size_t   broadPhaseChecks     = 0;
        size_t   broadPhaseCandidates = 0;
        size_t   collisionsDetected   = 0;
        size_t   debugColliderCount   = 0;
        size_t   debugSegmentCount    = 0;
        double   collectionMs         = 0.0;
        double   broadPhaseMs         = 0.0;
        double   narrowPhaseMs        = 0.0;
        double   debugRenderMs        = 0.0;
    };

    void resolveBody(Body& body, const WorldTransformComponent& transform, const ColliderComponent& collider);
    void printProfileAtInterval() const;

    std::vector<Body>                                bodies;
    std::vector<gts::physics::ResolvedColliderShape> shapes;
    std::vector<CollisionEvent>                      collisions;
    ProfileStats                                     profileStats;
};
