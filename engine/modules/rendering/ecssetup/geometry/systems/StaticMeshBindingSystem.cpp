#include "StaticMeshBindingSystem.h"

#include "RenderingControllerContext.h"
#include "GeometryBindingLifecycle.h"
#include "MeshBindingLifecycle.h"
#include "StaticMeshComponent.h"

void StaticMeshBindingSystem::update(const EcsControllerContext& ctx)
{
    auto pendingStatic = gts::rendering::takeStaticMeshRefreshes(ctx.world);
    if (pendingStatic.empty())
        return;

    auto& commands = ctx.world.commands();

    for (EntityId entityId : pendingStatic)
    {
        Entity entity{entityId};
        if (!ctx.world.hasComponent<StaticMeshComponent>(entity))
        {
            continue;
        }

        gts::rendering::syncStaticMeshBinding(
            ctx.world, entity, gts::rendering::controllerContext(ctx).resources, commands);
    }
}
