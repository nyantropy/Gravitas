#pragma once

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string>

#include "Entity.h"

class ECSWorld;

namespace gts::physics
{
    struct ColliderShape;
}

namespace gts::debugdraw
{
    struct ColliderHighlight
    {
        // The inspector uses one-based shape numbers. Zero shows the roles of every shape.
        uint32_t    shape  = 0;
        Entity      entity = INVALID_ENTITY;
        std::string manifest;
    };

    enum WorldOverlay : std::size_t
    {
        PhysicsColliders,
        Triggers,
        TerrainCollision,
        Lights,
        ParticleEffects,
        Cameras,
        ObjectBounds,
        OverlayCount
    };

    using WorldOverlays = std::bitset<OverlayCount>;

    inline constexpr WorldOverlays DefaultOverlays{(1u << Lights) | (1u << ParticleEffects)};

    struct ColliderFilter
    {
        bool solids;
        bool triggers;

        bool shows(const physics::ColliderShape& shape) const;
    };

    struct DebugDrawSettingsComponent
    {
        bool          enabled        = true;
        bool          transformAxes  = true;
        WorldOverlays overlays       = DefaultOverlays;
        bool          assetColliders = false;
        bool          cameraFrustum  = false;
        bool          pickRay        = false;

        ColliderHighlight colliderHighlight;

        float lineThickness = 0.025f;
        float axisLength    = 1.35f;
        float pickRayLength = 30.0f;

        ColliderFilter colliderFilter(const ECSWorld& world, Entity entity) const;
        void           resetGuides();
    };

    DebugDrawSettingsComponent& ensureSettings(ECSWorld& world);
} // namespace gts::debugdraw
