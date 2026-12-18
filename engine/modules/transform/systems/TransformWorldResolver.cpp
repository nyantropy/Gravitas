#include "TransformWorldResolver.h"

#include <algorithm>
#include <chrono>
#include <cstddef>

#include "ECSWorld.h"
#include "HierarchyComponent.h"
#include "TransformComponent.h"
#include "TransformDirtyHelpers.h"
#include "TransformWorldState.h"
#include "WorldTransformComponent.h"

namespace gts::transform
{
    namespace
    {
        using TimePoint = std::chrono::steady_clock::time_point;

        float elapsedMs(TimePoint start, TimePoint end)
        {
            return std::chrono::duration<float, std::milli>(end - start).count();
        }

        TransformResolveMetrics finishMetrics(TimePoint startTime, TransformResolveMetrics result)
        {
            result.cpuTimeMs = elapsedMs(startTime, std::chrono::steady_clock::now());
            return result;
        }
    } // namespace

    bool TransformWorldResolver::detailedMetricsEnabled = false;

    void TransformWorldResolver::setDetailedMetricsEnabled(bool enabled)
    {
        detailedMetricsEnabled = enabled;
    }

    TransformResolveMetrics TransformWorldResolver::resolve(ECSWorld& world)
    {
        const auto           startTime = std::chrono::steady_clock::now();
        TransformWorldState& state     = transformWorldState(world);
        if (state.transformDirtyEntities.empty())
            return finishMetrics(startTime, {});

        const bool              detailed = detailedMetricsEnabled;
        TransformResolveMetrics result;
        result.queuedTransforms = static_cast<uint32_t>(state.transformDirtyEntities.size());
        result.changedRoots     = result.queuedTransforms;

        const auto collectStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
        workItems.clear();
        // Descendants join this same pass as dirty roots expand the queue.
        for (size_t dirtyIndex = 0; dirtyIndex < state.transformDirtyEntities.size(); ++dirtyIndex)
        {
            const Entity entity{state.transformDirtyEntities[dirtyIndex]};
            ++result.processedTransforms;
            const auto queueStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
            if (world.hasComponent<HierarchyComponent>(entity))
            {
                const HierarchyComponent& hierarchy = world.getComponent<HierarchyComponent>(entity);
                for (Entity child : hierarchy.children)
                    queueTransformDirty(world, child);
            }
            if (detailed)
                result.queueChildrenCpuMs += elapsedMs(queueStart, std::chrono::steady_clock::now());

            if (!world.hasComponent<TransformComponent>(entity))
                continue;

            Entity parent = INVALID_ENTITY;
            if (world.hasComponent<HierarchyComponent>(entity))
                parent = world.getComponent<HierarchyComponent>(entity).parent;

            uint32_t depth   = 0;
            Entity   current = entity;
            while (current != INVALID_ENTITY && world.hasComponent<HierarchyComponent>(current))
            {
                const Entity ancestor = world.getComponent<HierarchyComponent>(current).parent;
                if (ancestor == INVALID_ENTITY || ancestor == current)
                    break;
                ++depth;
                current = ancestor;
                if (depth > MaxHierarchyDepth)
                    break;
            }
            workItems.push_back({entity, parent, depth});
        }
        result.workItems = static_cast<uint32_t>(workItems.size());
        if (detailed)
            result.workCollectionCpuMs = elapsedMs(collectStart, std::chrono::steady_clock::now());

        const auto scheduleStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
        batchRanges.clear();
        if (!workItems.empty())
        {
            std::stable_sort(workItems.begin(),
                             workItems.end(),
                             [](const TransformWorkItem& lhs, const TransformWorkItem& rhs)
                             {
                                 if (lhs.hierarchyDepth != rhs.hierarchyDepth)
                                     return lhs.hierarchyDepth < rhs.hierarchyDepth;
                                 return lhs.entity.id < rhs.entity.id;
                             });

            size_t levelBegin = 0;
            while (levelBegin < workItems.size())
            {
                const uint32_t depth    = workItems[levelBegin].hierarchyDepth;
                size_t         levelEnd = levelBegin + 1;
                while (levelEnd < workItems.size() && workItems[levelEnd].hierarchyDepth == depth)
                    ++levelEnd;
                ++result.hierarchyLevels;
                for (size_t begin = levelBegin; begin < levelEnd; begin += TargetBatchSize)
                {
                    const size_t end = std::min(begin + TargetBatchSize, levelEnd);
                    batchRanges.push_back({static_cast<uint32_t>(begin), static_cast<uint32_t>(end)});
                    result.maxBatchSize = std::max(result.maxBatchSize, static_cast<uint32_t>(end - begin));
                }
                levelBegin = levelEnd;
            }
            result.batches = static_cast<uint32_t>(batchRanges.size());
            result.averageBatchSize =
                result.batches == 0 ? 0.0f : static_cast<float>(workItems.size()) / static_cast<float>(result.batches);
        }
        if (detailed)
            result.hierarchySchedulingCpuMs = elapsedMs(scheduleStart, std::chrono::steady_clock::now());

        const auto gatherStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
        for (EntityId entityId : resultIndexTouchedEntities)
        {
            const size_t index = static_cast<size_t>(entityId);
            if (index < resultIndexByEntity.size())
                resultIndexByEntity[index] = InvalidResultIndex;
        }
        resultIndexTouchedEntities.clear();
        resolvedTransforms.clear();
        resolvedTransforms.reserve(workItems.size());
        if (detailed)
            result.inputGatherCpuMs = elapsedMs(gatherStart, std::chrono::steady_clock::now());

        // Parent results are available before their children. Publish only after
        // calculation, since adding resolved components can move ECS storage.
        const auto resolveStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
        for (const BatchRange& batch : batchRanges)
        {
            for (uint32_t index = batch.begin; index < batch.end; ++index)
            {
                const TransformWorkItem& item   = workItems[index];
                glm::mat4                matrix = world.getComponent<TransformComponent>(item.entity).getModelMatrix();
                if (item.parent != INVALID_ENTITY)
                {
                    glm::mat4      parentMatrix(1.0f);
                    const size_t   parentIndex  = static_cast<size_t>(item.parent.id);
                    const uint32_t parentResult = parentIndex < resultIndexByEntity.size()
                                                      ? resultIndexByEntity[parentIndex]
                                                      : InvalidResultIndex;
                    if (parentResult != InvalidResultIndex)
                        parentMatrix = resolvedTransforms[parentResult].matrix;
                    else if (world.hasComponent<WorldTransformComponent>(item.parent))
                        parentMatrix = world.getComponent<WorldTransformComponent>(item.parent).matrix;
                    else if (world.hasComponent<TransformComponent>(item.parent))
                        parentMatrix = world.getComponent<TransformComponent>(item.parent).getModelMatrix();
                    matrix = parentMatrix * matrix;
                }

                const uint32_t resultIndex = static_cast<uint32_t>(resolvedTransforms.size());
                resolvedTransforms.push_back({item.entity, matrix});
                const size_t entityIndex = static_cast<size_t>(item.entity.id);
                if (entityIndex >= resultIndexByEntity.size())
                    resultIndexByEntity.resize(entityIndex + 1, InvalidResultIndex);
                if (resultIndexByEntity[entityIndex] == InvalidResultIndex)
                    resultIndexTouchedEntities.push_back(item.entity.id);
                resultIndexByEntity[entityIndex] = resultIndex;
            }
        }
        if (detailed)
            result.matrixCalculationCpuMs = elapsedMs(resolveStart, std::chrono::steady_clock::now());
        result.resolveWorldCpuMs = result.matrixCalculationCpuMs;

        const auto publishStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
        for (const TransformResult& resolved : resolvedTransforms)
        {
            if (!world.hasComponent<WorldTransformComponent>(resolved.entity))
            {
                WorldTransformComponent transform;
                transform.matrix  = resolved.matrix;
                transform.version = 1;
                world.addComponent(resolved.entity, transform);
            }
            else
            {
                WorldTransformComponent& transform = world.getComponent<WorldTransformComponent>(resolved.entity);
                transform.matrix                   = resolved.matrix;
                transform.version                  = nextTransformVersion(transform.version);
            }

            const auto emitStart = detailed ? std::chrono::steady_clock::now() : TimePoint{};
            for (WorldTransformPublishedCallback callback : state.publicationCallbacks)
                callback(world, resolved.entity);
            if (detailed)
                result.changedListEmissionCpuMs += elapsedMs(emitStart, std::chrono::steady_clock::now());
            ++result.updatedWorldTransforms;
        }
        if (detailed)
            result.publishWorldCpuMs = elapsedMs(publishStart, std::chrono::steady_clock::now());

        for (EntityId id : state.transformDirtyEntities)
        {
            const size_t index = static_cast<size_t>(id);
            if (index < state.transformDirtyFlags.size())
                state.transformDirtyFlags[index] = 0;
        }
        state.transformDirtyEntities.clear();
        return finishMetrics(startTime, result);
    }
} // namespace gts::transform
