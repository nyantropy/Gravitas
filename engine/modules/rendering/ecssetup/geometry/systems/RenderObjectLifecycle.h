#pragma once

#include "ECSWorld.h"
#include "GeometryBindingLifecycle.h"
#include "IResourceProvider.h"
#include "MeshGpuComponent.h"
#include "RenderDirtyComponent.h"
#include "RenderGpuComponent.h"
#include "WorldTransformComponent.h"

namespace gts::rendering
{
    bool renderObjectReady(ECSWorld& world, Entity entity);

    void syncRenderObjectLifecycle(ECSWorld&                      world,
                                   Entity                         entity,
                                   IResourceProvider*             resources,
                                   ECSWorld::EntityCommandBuffer& commands);
} // namespace gts::rendering
