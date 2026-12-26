#include "DebugDrawSettingsComponent.h"
#include "ECSWorld.h"

namespace gts::debugdraw
{
    void DebugDrawSettingsComponent::resetGuides()
    {
        showCameras       = false;
        showColliders     = false;
        colliderHighlight = {};
    }

    DebugDrawSettingsComponent& ensureSettings(ECSWorld& world)
    {
        if (!world.hasAny<DebugDrawSettingsComponent>())
            return world.createSingleton<DebugDrawSettingsComponent>();
        return world.getSingleton<DebugDrawSettingsComponent>();
    }
} // namespace gts::debugdraw
