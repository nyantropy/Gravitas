#pragma once

#include <optional>
#include <vector>

#include "CapsuleSweepHit.h"
#include "Entity.h"
#include "GlmConfig.h"
#include "KinematicWalkerComponent.h"
#include "ResolvedColliderShape.h"

class PhysicsWorld;

namespace gts::physics
{
    struct GroundContact
    {
        WalkerSupport kind   = WalkerSupport::Unsupported;
        double        height = 0.0;
        double        drop   = 0.0;
        glm::dvec3    normal{0.0};
    };

    class WalkerTerrain
    {
        public:
        WalkerTerrain(const PhysicsWorld&             physics,
                      Entity                          entity,
                      const ResolvedColliderShape&    capsule,
                      const glm::vec3&                origin,
                      const KinematicWalkerComponent& motion);

        std::optional<CapsuleSweepHit> sweep(const glm::dvec3& position, const glm::dvec3& displacement);
        GroundContact                  ground(const glm::dvec3& position, double reach = 0.0);
        std::optional<glm::dvec3>      step(const glm::dvec3&        position,
                                            const glm::dvec3&        forward,
                                            double                   supportHeight,
                                            const CapsuleSweepHit&   obstacle,
                                            std::vector<glm::dvec3>& path);

        bool         withinStep(double from, double to) const;
        bool         hasTread(const glm::dvec3& point);
        const double minGroundY;

        private:
        const PhysicsWorld&   physics;
        const Entity          entity;
        ResolvedColliderShape moving;
        const glm::dvec3      offset;
        double                footOffset;
        const double          stepHeight;
        const double          tolerance;
    };
} // namespace gts::physics
