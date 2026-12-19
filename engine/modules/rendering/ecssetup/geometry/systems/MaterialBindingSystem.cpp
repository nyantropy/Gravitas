#include "MaterialBindingSystem.h"

void MaterialBindingSystem::update(const EcsControllerContext& ctx)
{
    auto pendingMaterials = gts::rendering::takeMaterialRefreshes(ctx.world);

    auto& commands = ctx.world.commands();
    for (EntityId entityId : pendingMaterials)
    {
        Entity entity{entityId};
        gts::rendering::syncWorldTextMaterialBinding(
            ctx.world, entity, gts::rendering::controllerContext(ctx).resources, commands);
    }

    gts::rendering::MaterialRuntime&    materials      = gts::rendering::materialRuntime(ctx.world);
    auto&                               lifecycleState = gts::rendering::geometryBindingLifecycleState(ctx.world);
    Metrics&                            metrics        = lifecycleState.materialMetrics;
    std::vector<MaterialInstanceHandle> queuedMaterials =
        gts::rendering::MaterialRuntimeAccess::takeQueuedMaterialSyncs(materials);
    metrics.queuedMaterials += static_cast<uint32_t>(queuedMaterials.size());

    for (MaterialInstanceHandle handle : queuedMaterials)
    {
        if (!handle.valid())
            continue;

        if (!materials.isInstanceAlive(handle))
        {
            gts::rendering::MaterialRuntime& materials = gts::rendering::materialRuntime(ctx.world);
            const std::vector<Entity>        users     = gts::rendering::materialUsers(ctx.world, handle);
            if (users.empty())
                continue;

            const MaterialInstanceHandle fallback = materials.defaultMaterial();
            if (gts::rendering::MaterialRuntimeAccess::materialNeedsGpuSync(materials, fallback))
            {
                gts::rendering::MaterialRuntimeAccess::synchronizeGpuState(
                    materials, fallback, gts::rendering::controllerContext(ctx).resources);
                metrics.synchronizedMaterials += 1;
            }

            for (Entity entity : users)
            {
                if (!ctx.world.hasComponent<MaterialReferenceComponent>(entity))
                {
                    gts::rendering::unregisterMaterialUser(ctx.world, entity);
                    continue;
                }

                MaterialReferenceComponent& reference = ctx.world.getComponent<MaterialReferenceComponent>(entity);
                if (reference.material != handle)
                {
                    gts::rendering::registerMaterialUser(ctx.world, entity, reference.material, false);
                    continue;
                }

                reference.material = fallback;
                gts::rendering::registerMaterialUser(ctx.world, entity, fallback, false);
                gts::rendering::markMaterialRepresentationDirty(ctx.world, entity);
                gts::rendering::queueRenderObjectRefresh(ctx.world, entity);
                metrics.fallbackSubstitutions += 1;
                metrics.userInvalidations += 1;
            }
            continue;
        }

        if (!gts::rendering::MaterialRuntimeAccess::materialNeedsGpuSync(materials, handle))
            continue;

        const MaterialSyncResult result = gts::rendering::MaterialRuntimeAccess::synchronizeGpuState(
            materials, handle, gts::rendering::controllerContext(ctx).resources);
        metrics.synchronizedMaterials += 1;
        if (!result.changed || !result.topologyChanged)
            continue;

        {
            const std::vector<Entity> users = gts::rendering::materialUsers(ctx.world, handle);
            for (Entity entity : users)
            {
                if (!ctx.world.hasComponent<MaterialReferenceComponent>(entity))
                    continue;

                const MaterialReferenceComponent& reference =
                    ctx.world.getComponent<MaterialReferenceComponent>(entity);
                if (reference.material != handle)
                    continue;

                gts::rendering::markMaterialRepresentationDirty(ctx.world, entity);
                gts::rendering::queueRenderObjectRefresh(ctx.world, entity);
                metrics.userInvalidations += 1;
            }
        }
    }

    lastMetrics                    = metrics;
    lifecycleState.materialMetrics = {};
}

MaterialBindingSystem::Metrics MaterialBindingSystem::getLastMetrics()
{
    return lastMetrics;
}

MaterialBindingSystem::Metrics MaterialBindingSystem::lastMetrics{};
