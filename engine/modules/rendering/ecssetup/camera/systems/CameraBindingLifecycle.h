#pragma once

#include <unordered_set>

#include "CameraDescriptionComponent.h"
#include "ECSWorld.h"

#include "RenderLifecycleState.h"

namespace gts::rendering
{

    void resetCameraBindingLifecycleState(ECSWorld& world);

    std::unordered_set<EntityId> takeCameraRefreshes(ECSWorld& world);

    std::unordered_set<EntityId> takeCameraCleanupEntities(ECSWorld& world);

    void queueCameraRefresh(ECSWorld& world, Entity entity);

    void queueCameraCleanup(ECSWorld& world, Entity entity);
} // namespace gts::rendering
