#include "DebugDrawSettingsComponent.h"
#include "ECSWorld.h"

namespace gts::debugdraw
{
    DebugDrawSettingsComponent& ensureSettings(ECSWorld& world)
    {
        if (!world.hasAny<DebugDrawSettingsComponent>())
            return world.createSingleton<DebugDrawSettingsComponent>();
        return world.getSingleton<DebugDrawSettingsComponent>();
    }
} // namespace gts::debugdraw
