#include "RenderableCleanupSystem.h"

#include "GeometryBindingLifecycle.h"
#include "MeshGpuComponent.h"
#include "RenderGpuComponent.h"
#include "RenderObjectLifecycle.h"

void RenderableCleanupSystem::update(const EcsControllerContext& ctx)
{
    auto pendingCleanup = gts::rendering::takeRenderableCleanupEntities(ctx.world);
    if (pendingCleanup.empty())
        return;

    auto& commands = ctx.world.commands();
    for (EntityId entityId : pendingCleanup)
    {
        Entity entity{entityId};
        if (!gts::rendering::hasRenderableGeometryDescriptor(ctx.world, entity))
            gts::rendering::scheduleMeshGpuCleanup(ctx.world, commands, entity);

        if (!gts::rendering::renderObjectReady(ctx.world, entity))
            gts::rendering::scheduleRenderObjectCleanup(ctx.world, commands, entity);
    }
}
