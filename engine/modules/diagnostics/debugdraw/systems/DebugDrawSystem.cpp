#include "DebugDrawSystem.h"
#include "BoundsComponent.h"
#include "DebugDrawRenderableComponent.h"
#include "DynamicMeshComponent.h"
#include "ECSWorld.h"
#include "EcsControllerContext.h"
#include "GeometryBindingLifecycle.h"
#include "GraphicsConstants.h"
#include "MaterialReferenceHelpers.h"
#include "RenderDirtyComponent.h"
#include "TransformComponent.h"
#include "GtsStaticVertex.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
namespace gts::debugdraw
{
    DebugDrawSystem::DebugDrawSystem()
    {
        batchEntities.fill(Entity{InvalidEntityId});
    }
    bool DebugDrawSystem::isBatchEntityAlive(ECSWorld& world, Entity entity)
    {
        return entity.id != InvalidEntityId && world.hasComponent<DebugDrawRenderableComponent>(entity);
    }
    void DebugDrawSystem::destroyBatch(ECSWorld& world, size_t index)
    {
        Entity entity = batchEntities[index];
        if (isBatchEntityAlive(world, entity))
            world.destroyEntity(entity);
        batchEntities[index]   = Entity{InvalidEntityId};
        batchCacheValid[index] = false;
        batchHashes[index]     = 0;
        batchLineCounts[index] = 0;
    }
    void DebugDrawSystem::update(const EcsControllerContext& ctx)
    {
        ECSWorld& world = ctx.world;
        if (!world.hasAny<DebugDrawQueueComponent>() || world.getSingleton<DebugDrawQueueComponent>().empty())
        {
            for (size_t i = 0; i < batchEntities.size(); ++i)
                destroyBatch(world, i);
            return;
        }
        auto& queue = world.getSingleton<DebugDrawQueueComponent>();
        for (size_t i = 0; i < DebugDrawColorCount; ++i)
        {
            const auto& batch = queue.lineBatches[i];
            if (batch.empty())
            {
                destroyBatch(world, i);
                continue;
            }
            const DebugDrawColor color  = static_cast<DebugDrawColor>(i);
            Entity               entity = batchEntities[i];
            if (!isBatchEntityAlive(world, entity))
            {
                batchCacheValid[i] = false;
                entity             = world.createEntity();
                batchEntities[i]   = entity;

                gts::rendering::SurfaceMaterialDescriptor material;
                material.texturePath     = GraphicsConstants::ENGINE_RESOURCES + "/textures/engine_debug_neutral.png";
                material.baseColor       = {1.0f, 1.0f, 1.0f, (color == DebugDrawColor::Grey ? 0.55f : 0.92f)};
                material.doubleSided     = true;
                material.shaderFamily    = MaterialShaderFamily::Unlit;
                material.vertexColorOnly = true;

                DebugDrawRenderableComponent renderable;
                renderable.color = color;

                DynamicMeshComponent mesh;

                BoundsComponent bounds;
                bounds.min = {-0.01f, -0.01f, -0.01f};
                bounds.max = {0.01f, 0.01f, 0.01f};

                world.addComponent(entity, TransformComponent{});
                world.addComponent(entity, gts::rendering::sharedSurfaceMaterialReference(world, material));
                world.addComponent(entity, mesh);
                world.addComponent(entity, bounds);
                world.addComponent(entity, renderable);
            }
            const size_t signature = queue.batchSignatures[i];
            if (batchCacheValid[i] && batchHashes[i] == signature && batchLineCounts[i] == batch.size())
                continue;

            auto& mesh       = world.getComponent<DynamicMeshComponent>(entity);
            auto& bounds     = world.getComponent<BoundsComponent>(entity);
            auto& renderable = world.getComponent<DebugDrawRenderableComponent>(entity);
            mesh.vertices.clear();
            mesh.indices.clear();
            mesh.vertices.reserve(batch.size() * 8);
            mesh.indices.reserve(batch.size() * 36);
            glm::vec3 min(std::numeric_limits<float>::max());
            glm::vec3 max(std::numeric_limits<float>::lowest());
            bool      hasBounds = false;
            for (const DebugDrawLine& line : batch)
            {
                const glm::vec3 delta  = line.end - line.start;
                const float     length = glm::length(delta);
                if (length <= 0.0001f)
                    continue;

                const glm::vec3 axis     = delta / length;
                const glm::vec3 fallback = std::abs(glm::dot(axis, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.92f
                                               ? glm::vec3(1.0f, 0.0f, 0.0f)
                                               : glm::vec3(0.0f, 1.0f, 0.0f);
                const glm::vec3 side     = glm::normalize(glm::cross(axis, fallback));
                const glm::vec3 up       = glm::normalize(glm::cross(side, axis));
                const float     half     = std::max(0.001f, line.thickness * 0.5f);

                std::array<glm::vec3, 8> corners{line.start - side * half - up * half,
                                                 line.start + side * half - up * half,
                                                 line.start + side * half + up * half,
                                                 line.start - side * half + up * half,
                                                 line.end - side * half - up * half,
                                                 line.end + side * half - up * half,
                                                 line.end + side * half + up * half,
                                                 line.end - side * half + up * half};

                const uint32_t start = static_cast<uint32_t>(mesh.vertices.size());
                glm::vec3      vertexColor(1.0f);
                switch (line.color)
                {
                case DebugDrawColor::White:
                    break;
                case DebugDrawColor::Red:
                    vertexColor = glm::vec3{1.0f, 0.02f, 0.02f};
                    break;
                case DebugDrawColor::Green:
                    vertexColor = glm::vec3{0.0f, 0.82f, 0.18f};
                    break;
                case DebugDrawColor::Blue:
                    vertexColor = glm::vec3{0.02f, 0.28f, 1.0f};
                    break;
                case DebugDrawColor::Cyan:
                    vertexColor = glm::vec3{0.0f, 0.88f, 1.0f};
                    break;
                case DebugDrawColor::Yellow:
                    vertexColor = glm::vec3{1.0f, 0.78f, 0.08f};
                    break;
                case DebugDrawColor::Orange:
                    vertexColor = glm::vec3{1.0f, 0.38f, 0.02f};
                    break;
                case DebugDrawColor::Purple:
                    vertexColor = glm::vec3{0.68f, 0.24f, 1.0f};
                    break;
                case DebugDrawColor::Grey:
                    vertexColor = glm::vec3{0.55f, 0.58f, 0.62f};
                    break;
                }
                for (const glm::vec3& corner : corners)
                {
                    mesh.vertices.push_back(
                        {.pos = corner, .color = glm::vec4(vertexColor, 1.0f), .texCoord = {0.0f, 0.0f}});
                    min       = glm::min(min, corner);
                    max       = glm::max(max, corner);
                    hasBounds = true;
                }

                constexpr std::array<uint32_t, 36> boxIndices{0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6, 0, 4, 5, 0, 5, 1,
                                                              1, 5, 6, 1, 6, 2, 2, 6, 7, 2, 7, 3, 3, 7, 4, 3, 4, 0};
                for (uint32_t index : boxIndices)
                    mesh.indices.push_back(start + index);
            }
            if (hasBounds)
            {
                const glm::vec3 pad(0.05f);
                bounds.min = min - pad;
                bounds.max = max + pad;
            }
            else
            {
                bounds.min = {-0.01f, -0.01f, -0.01f};
                bounds.max = {0.01f, 0.01f, 0.01f};
            }
            ++renderable.geometryVersion;
            mesh.geometryVersion = renderable.geometryVersion;
            if (world.hasComponent<RenderDirtyComponent>(entity))
                world.getComponent<RenderDirtyComponent>(entity).meshDirty = true;
            gts::rendering::queueRenderSnapshotDirty(world, entity);
            gts::rendering::queueDynamicMeshGeometryRefresh(world, entity);
            batchCacheValid[i] = true;
            batchHashes[i]     = signature;
            batchLineCounts[i] = batch.size();
        }
        queue.clear();
    }
} // namespace gts::debugdraw
