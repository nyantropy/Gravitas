#include "ProceduralPreview.h"
#include "ProceduralPart.h"
#include "ToolEntityLabelComponent.h"
#include "ToolInternalComponent.h"
#include "BoundsComponent.h"
#include "DynamicMeshComponent.h"
#include "MaterialReferenceHelpers.h"
#include "ECSWorld.h"
#include "HiddenVisualComponent.h"
#include "VisualVisibility.h"
#include "TransformHierarchyHelpers.h"
#include <algorithm>
#include <stdexcept>
#include <utility>
namespace gts::tools
{
    void ProceduralPreview::clear(ECSWorld& world)
    {
        for (auto entity : hidden)
            if (world.hasComponent<ToolProceduralPartComponent>(entity))
                rendering::setVisualVisible(world, entity, true);
        for (const auto& [key, entity] : meshes)
            if (world.hasComponent<DynamicMeshComponent>(entity))
                world.destroyEntity(entity);
        hidden.clear();
        meshes.clear();
        previous.reset();
        owner = INVALID_ENTITY;
        dirty = true;
    }

    void ProceduralPreview::refresh(ECSWorld&                 world,
                                    Entity                    root,
                                    Entity                    anchor,
                                    const ViewportEditing&    host,
                                    const scene::Composition& content,
                                    const std::string&        gridKey)
    {
        if (owner != root && owner != INVALID_ENTITY)
            clear(world);
        if (!dirty || !host.procedural || content.id != host.proceduralPrefab)
            return;
        try
        {
            auto updates = host.procedural(content, previous ? &*previous : nullptr, gridKey);
            if (!previous && anchor != INVALID_ENTITY)
            {
                world.forEachNonstructural<const ToolProceduralPartComponent>(
                    [&](Entity entity, const auto& part)
                    {
                        if (part.anchor == anchor && !world.hasComponent<rendering::HiddenVisualComponent>(entity))
                            hidden.push_back(entity);
                    });
                for (auto entity : hidden)
                    rendering::setVisualVisible(world, entity, false);
            }
            owner = root;
            for (auto& part : updates)
            {
                const auto it = meshes.find(part.key);
                if (part.indices.empty())
                {
                    if (it != meshes.end())
                    {
                        world.destroyEntity(it->second);
                        meshes.erase(it);
                    }
                    continue;
                }
                if (part.indices.size() % 3 || std::ranges::any_of(part.indices,
                                                                   [&](auto index)
                                                                   {
                                                                       return index >= part.vertices.size();
                                                                   }))
                    throw std::invalid_argument("Invalid procedural triangles in " + part.key);
                BoundsComponent bounds;
                bounds.min = bounds.max = part.vertices.front().pos;
                for (const auto& vertex : part.vertices)
                {
                    bounds.min = glm::min(bounds.min, vertex.pos);
                    bounds.max = glm::max(bounds.max, vertex.pos);
                }
                rendering::SurfaceMaterialDescriptor style;
                style.texturePath   = part.texturePath;
                style.baseColor     = part.tint;
                const auto material = rendering::sharedSurfaceMaterialReference(world, style);
                if (it == meshes.end())
                {
                    DynamicMeshComponent mesh{std::move(part.vertices), std::move(part.indices), 1};
                    const auto entity = world.createEntityWith(TransformComponent{},
                                                               std::move(mesh),
                                                               bounds,
                                                               ProceduralPreviewComponent{},
                                                               material,
                                                               ToolInternalComponent{},
                                                               ToolEntityLabelComponent{part.key, "Tools", false});
                    meshes.emplace(part.key, entity);
                    transform::attachToParent(world, entity, root);
                }
                else
                {
                    const auto entity                           = it->second;
                    auto&      mesh                             = world.getComponent<DynamicMeshComponent>(entity);
                    mesh.vertices                               = std::move(part.vertices);
                    mesh.indices                                = std::move(part.indices);
                    world.getComponent<BoundsComponent>(entity) = bounds;
                    world.getComponent<MaterialReferenceComponent>(entity) = material;
                    rendering::markDynamicMeshChanged(world, entity);
                }
            }
            previous = content;
            dirty    = false;
        }
        catch (...)
        {
            clear(world);
            dirty = false;
            throw;
        }
    }
} // namespace gts::tools
