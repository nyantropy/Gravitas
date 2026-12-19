#include "QuadMeshBindingSystem.h"

#include "RenderingControllerContext.h"
#include "GeometryBindingLifecycle.h"
#include "MeshBindingLifecycle.h"
#include "QuadMeshComponent.h"

void QuadMeshBindingSystem::update(const EcsControllerContext& ctx)
{
    auto pendingQuads = gts::rendering::takeQuadMeshRefreshes(ctx.world);
    if (pendingQuads.empty())
        return;

    auto& commands = ctx.world.commands();
    for (EntityId entityId : pendingQuads)
    {
        Entity entity{entityId};
        if (!ctx.world.hasComponent<QuadMeshComponent>(entity))
        {
            continue;
        }

        gts::rendering::syncQuadMeshBinding(
            ctx.world, entity, gts::rendering::controllerContext(ctx).resources, commands);
    }
}
