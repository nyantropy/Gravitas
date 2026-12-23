#include "EngineToolSelectionHighlightSystem.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>
#include "BoundsComponent.h"
#include "ECSControllerSystem.h"
#include "ECSWorld.h"
#include "EngineToolSelectionHelpers.h"
#include "EngineToolSelectionHighlightComponent.h"
#include "EngineToolStateComponent.h"
#include "GeometryBindingLifecycle.h"
#include "GraphicsConstants.h"
#include "DynamicMeshComponent.h"
#include "MaterialReferenceHelpers.h"
#include "ToolEntityLabelComponent.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformMatrixHelpers.h"
#include "GtsStaticVertex.h"
#include "WorldTransformComponent.h"

namespace gts::tools
{
    void EngineToolSelectionHighlightSystem::update(const EcsControllerContext& ctx)
    {
        auto& highlight = ctx.world.hasAny<EngineToolSelectionHighlightComponent>()
                              ? ctx.world.getSingleton<EngineToolSelectionHighlightComponent>()
                              : ctx.world.createSingleton<EngineToolSelectionHighlightComponent>();
        if (!ctx.world.hasAny<EngineToolStateComponent>())
        {
            destroyHighlight(ctx.world, highlight);
            return;
        }

        EngineToolStateComponent& state = ctx.world.getSingleton<EngineToolStateComponent>();
        if (!state.visible || !isValidToolEntity(state.selectedEntity) ||
            !ctx.world.hasComponent<WorldTransformComponent>(state.selectedEntity) ||
            !ctx.world.hasComponent<BoundsComponent>(state.selectedEntity) ||
            isToolInternalEntity(ctx.world, state.selectedEntity))
        {
            destroyHighlight(ctx.world, highlight);
            return;
        }

        if (!isValidToolEntity(highlight.highlightEntity) ||
            !ctx.world.hasComponent<TransformComponent>(highlight.highlightEntity))
        {
            Entity entity             = ctx.world.createEntity();
            highlight.highlightEntity = entity;
            highlight.targetEntity    = invalidToolEntity();

            gts::rendering::SurfaceMaterialDescriptor material;
            material.texturePath     = GraphicsConstants::ENGINE_RESOURCES + "/textures/engine_debug_neutral.png";
            material.baseColor       = {1.0f, 1.0f, 1.0f, 0.92f};
            material.doubleSided     = true;
            material.shaderFamily    = MaterialShaderFamily::Unlit;
            material.vertexColorOnly = true;

            ToolEntityLabelComponent label;
            label.name       = "Tool Selection Highlight";
            label.category   = "Tools";
            label.selectable = false;

            ctx.world.addComponent(entity, TransformComponent{});
            ctx.world.addComponent(entity, gts::rendering::sharedSurfaceMaterialReference(ctx.world, material));
            ctx.world.addComponent(entity, DynamicMeshComponent{});
            ctx.world.addComponent(entity, BoundsComponent{});
            ctx.world.addComponent(entity, label);
            gts::rendering::queueDynamicMeshRefresh(ctx.world, entity);
        }
        if (!isValidToolEntity(highlight.highlightEntity) ||
            !ctx.world.hasComponent<TransformComponent>(highlight.highlightEntity))
        {
            return;
        }

        const WorldTransformComponent& targetTransform =
            ctx.world.getComponent<WorldTransformComponent>(state.selectedEntity);
        const BoundsComponent& targetBounds = ctx.world.getComponent<BoundsComponent>(state.selectedEntity);

        TransformComponent& highlightTransform = ctx.world.getComponent<TransformComponent>(highlight.highlightEntity);
        gts::transform::decomposeMatrixToTransform(targetTransform.matrix, highlightTransform);
        gts::transform::markDirty(ctx.world, highlight.highlightEntity);

        if (highlight.targetEntity.id == state.selectedEntity.id)
            return;

        DynamicMeshComponent& mesh            = ctx.world.getComponent<DynamicMeshComponent>(highlight.highlightEntity);
        BoundsComponent&      bounds          = ctx.world.getComponent<BoundsComponent>(highlight.highlightEntity);
        const uint64_t        geometryVersion = ++highlight.geometryVersion;

        mesh.geometryVersion = geometryVersion;
        mesh.vertices.clear();
        mesh.indices.clear();

        const glm::vec3 size      = targetBounds.max - targetBounds.min;
        const float     maxDim    = std::max({std::abs(size.x), std::abs(size.y), std::abs(size.z), 1.0f});
        const float     thickness = std::clamp(maxDim * 0.005f, 0.004f, 0.020f);
        const glm::vec3 pad(thickness);

        const glm::vec3 min = targetBounds.min - pad;
        const glm::vec3 max = targetBounds.max + pad;

        const std::array<float, 2> ys{min.y, max.y};
        const std::array<float, 2> zs{min.z, max.z};
        for (float y : ys)
            for (float z : zs)
                addBox(mesh.vertices,
                       mesh.indices,
                       {min.x, y - thickness, z - thickness},
                       {max.x, y + thickness, z + thickness});

        const std::array<float, 2> xs{min.x, max.x};
        for (float x : xs)
            for (float z : zs)
                addBox(mesh.vertices,
                       mesh.indices,
                       {x - thickness, min.y, z - thickness},
                       {x + thickness, max.y, z + thickness});

        for (float x : xs)
            for (float y : ys)
                addBox(mesh.vertices,
                       mesh.indices,
                       {x - thickness, y - thickness, min.z},
                       {x + thickness, y + thickness, max.z});

        bounds.min = min - pad;
        bounds.max = max + pad;

        highlight.targetEntity = state.selectedEntity;
        gts::rendering::queueDynamicMeshGeometryRefresh(ctx.world, highlight.highlightEntity);
    }

    void EngineToolSelectionHighlightSystem::destroyHighlight(ECSWorld&                              world,
                                                              EngineToolSelectionHighlightComponent& highlight)
    {
        if (isValidToolEntity(highlight.highlightEntity) &&
            world.hasComponent<TransformComponent>(highlight.highlightEntity))
        {
            world.destroyEntity(highlight.highlightEntity);
        }
        highlight = {};
    }

    void EngineToolSelectionHighlightSystem::addBox(std::vector<GtsStaticVertex>& vertices,
                                                    std::vector<uint32_t>&        indices,
                                                    const glm::vec3&              min,
                                                    const glm::vec3&              max)
    {
        const uint32_t  start = static_cast<uint32_t>(vertices.size());
        const glm::vec3 color{1.0f, 0.78f, 0.08f};
        vertices.push_back({.pos = {min.x, min.y, min.z}, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 0.0f}});
        vertices.push_back({.pos = {max.x, min.y, min.z}, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 0.0f}});
        vertices.push_back({.pos = {max.x, max.y, min.z}, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 1.0f}});
        vertices.push_back({.pos = {min.x, max.y, min.z}, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 1.0f}});
        vertices.push_back({.pos = {min.x, min.y, max.z}, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 0.0f}});
        vertices.push_back({.pos = {max.x, min.y, max.z}, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 0.0f}});
        vertices.push_back({.pos = {max.x, max.y, max.z}, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 1.0f}});
        vertices.push_back({.pos = {min.x, max.y, max.z}, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 1.0f}});

        const std::array<uint32_t, 36> boxIndices{0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6, 0, 4, 5, 0, 5, 1,
                                                  1, 5, 6, 1, 6, 2, 2, 6, 7, 2, 7, 3, 3, 7, 4, 3, 4, 0};

        for (uint32_t index : boxIndices)
            indices.push_back(start + index);
    }
} // namespace gts::tools
