#include "RenderObjectLifecycleSystem.h"

#include "RenderingControllerContext.h"
#include "GeometryBindingLifecycle.h"
#include "RenderObjectLifecycle.h"

void RenderObjectLifecycleSystem::update(const EcsControllerContext& ctx)
{
    auto pendingRenderObjects = gts::rendering::takeRenderObjectRefreshes(ctx.world);
    if (pendingRenderObjects.empty())
        return;

    auto& commands = ctx.world.commands();
    for (EntityId entityId : pendingRenderObjects)
        gts::rendering::syncRenderObjectLifecycle(
            ctx.world, Entity{entityId}, gts::rendering::controllerContext(ctx).resources, commands);
}
