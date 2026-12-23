#include "WorldTextBindingSystem.h"

#include "GeometryBounds.h"

#include "IResourceProvider.h"

void WorldTextBindingSystem::update(const EcsControllerContext& ctx)
{
    if (gts::rendering::controllerContext(ctx).resources == nullptr)
        return;

    auto& commands = ctx.world.commands();
    ctx.world.forEach<WorldTextComponent, WorldTextRuntimeComponent, TransformComponent>(
        [&](Entity e, WorldTextComponent& wtc, WorldTextRuntimeComponent& runtime, TransformComponent&)
        {
            if (wtc.text.empty() || wtc.fontPath.empty())
            {
                cleanupTextMesh(ctx.world, commands, e, runtime, wtc);
                return;
            }

            if (runtime.fontID == 0 || runtime.boundFontPath != wtc.fontPath)
            {
                runtime.fontID        = gts::rendering::controllerContext(ctx).resources->requestFont(wtc.fontPath);
                runtime.boundFontPath = wtc.fontPath;
            }

            const BitmapFont* font = gts::rendering::controllerContext(ctx).resources->getFont(runtime.fontID);
            if (font == nullptr)
            {
                cleanupTextMesh(ctx.world, commands, e, runtime, wtc);
                return;
            }

            const bool hasMeshGpu = ctx.world.hasComponent<MeshGpuComponent>(e);

            MeshGpuComponent meshGpu = hasMeshGpu ? ctx.world.getComponent<MeshGpuComponent>(e) : MeshGpuComponent{};

            const bool layoutChanged   = !runtime.initialized || runtime.lastText != wtc.text ||
                                         runtime.lastFontPath != wtc.fontPath || runtime.lastScale != wtc.scale;
            const bool materialChanged = !ctx.world.hasComponent<MaterialReferenceComponent>(e) ||
                                         !runtime.initialized || runtime.lastTint != wtc.tint ||
                                         runtime.lastFontPath != wtc.fontPath;
            const bool needsMeshUpload =
                layoutChanged || !hasMeshGpu || meshGpu.meshID == 0 || !meshGpu.ownsProceduralMeshResource;

            if (needsMeshUpload)
            {
                std::vector<GtsStaticVertex> verts;
                std::vector<uint32_t>        indices;
                GlyphLayoutEngine::buildWorldTextGeometry(wtc, *font, verts, indices);

                if (verts.empty() || indices.empty())
                {
                    cleanupTextMesh(ctx.world, commands, e, runtime, wtc);
                    return;
                }

                const mesh_id_type existingId = meshGpu.ownsProceduralMeshResource ? meshGpu.meshID : 0;
                meshGpu.meshID                = gts::rendering::controllerContext(ctx).resources->uploadProceduralMesh(
                    existingId, verts, indices, StandardVertexAttributes);
                meshGpu.ownsProceduralMeshResource  = true;
                meshGpu.boundStaticMesh             = {};
                meshGpu.boundQuadWidth              = 0.0f;
                meshGpu.boundQuadHeight             = 0.0f;
                meshGpu.boundDynamicGeometryVersion = 0;
                meshGpu.dynamicIndexUsedBytes       = static_cast<uint32_t>(indices.size() * sizeof(uint32_t));
                gts::rendering::updateMeshBounds(ctx.world, e, verts);

                gts::rendering::markMeshRepresentationDirty(ctx.world, e);
                gts::rendering::queueRenderObjectRefresh(ctx.world, e);
            }

            if (materialChanged)
                gts::rendering::queueMaterialRefresh(ctx.world, e);
            cacheDescriptor(runtime, wtc);

            if (hasMeshGpu)
                ctx.world.getComponent<MeshGpuComponent>(e) = meshGpu;
            else
                commands.addComponent<MeshGpuComponent>(e, meshGpu);

            if (needsMeshUpload)
                gts::transform::markDirty(ctx.world, e);
        });
}

void WorldTextBindingSystem::cacheDescriptor(WorldTextRuntimeComponent& runtime, const WorldTextComponent& text)
{
    runtime.lastText     = text.text;
    runtime.lastFontPath = text.fontPath;
    runtime.lastScale    = text.scale;
    runtime.lastTint     = text.tint;
    runtime.initialized  = true;
}

void WorldTextBindingSystem::cleanupTextMesh(ECSWorld&                      world,
                                             ECSWorld::EntityCommandBuffer& commands,
                                             Entity                         entity,
                                             WorldTextRuntimeComponent&     runtime,
                                             const WorldTextComponent&      text)
{
    gts::rendering::scheduleMeshGpuCleanup(world, commands, entity);
    gts::rendering::queueRenderableCleanup(world, entity);
    cacheDescriptor(runtime, text);
}
