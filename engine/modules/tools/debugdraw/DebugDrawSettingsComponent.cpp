#include "DebugDrawSettingsComponent.h"
#include "ColliderShape.h"
#include "ECSWorld.h"
#include "SceneComposition.h"

namespace gts::debugdraw
{
    bool ColliderFilter::shows(const physics::ColliderShape& shape) const
    {
        return shape.role == physics::ColliderRole::Trigger ? triggers : solids;
    }

    ColliderFilter DebugDrawSettingsComponent::colliderFilter(const ECSWorld& world, Entity entity) const
    {
        using Node = scene::CompositionNodeComponent;
        const bool terrain =
            world.hasComponent<Node>(entity) && world.getComponent<Node>(entity).kind == Node::Kind::Terrain;
        return {overlays[terrain ? TerrainCollision : PhysicsColliders], overlays[Triggers]};
    }

    void DebugDrawSettingsComponent::resetGuides()
    {
        overlays          = DefaultOverlays;
        assetColliders    = false;
        colliderHighlight = {};
    }

    DebugDrawSettingsComponent& ensureSettings(ECSWorld& world)
    {
        if (!world.hasAny<DebugDrawSettingsComponent>())
            return world.createSingleton<DebugDrawSettingsComponent>();
        return world.getSingleton<DebugDrawSettingsComponent>();
    }
} // namespace gts::debugdraw
