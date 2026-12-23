#include "GtsFrameGraph.h"
#include "VulkanTimestampManager.h"
#include "GtsRenderStage.h"

#include <chrono>
#include <algorithm>
#include <cassert>
#include <queue>
#include <set>
#include <unordered_map>

namespace
{
    using Clock = std::chrono::steady_clock;

    float elapsedMs(Clock::time_point start, Clock::time_point end)
    {
        return std::chrono::duration<float, std::milli>(end - start).count();
    }
} // namespace

// ── Resource registration ─────────────────────────────────────────────────

GtsResourceHandle
GtsFrameGraph::importResource(VkImage image, VkImageAspectFlags aspectMask, VkImageLayout initialLayout)
{
    GtsFrameGraphResource resource;
    resource.image         = image;
    resource.aspectMask    = aspectMask;
    resource.currentLayout = initialLayout;
    const auto handle      = static_cast<GtsResourceHandle>(resources.size());
    resources.push_back(resource);
    return handle;
}

// ── Swapchain handle management ───────────────────────────────────────────

void GtsFrameGraph::registerSwapchainHandle(uint32_t imageIndex, GtsResourceHandle handle)
{
    if (swapchainHandles.size() <= imageIndex)
        swapchainHandles.resize(imageIndex + 1, GTS_INVALID_RESOURCE);
    swapchainHandles[imageIndex] = handle;
}

GtsResourceHandle GtsFrameGraph::getSwapchainHandle(uint32_t imageIndex) const
{
    if (imageIndex >= swapchainHandles.size())
        throw std::runtime_error("GtsFrameGraph: swapchain imageIndex out of range");
    return swapchainHandles[imageIndex];
}

VkImage GtsFrameGraph::image(const GtsResourceHandle handle, const uint32_t imageIndex) const
{
    return resources.at(resolveHandle(handle, imageIndex)).image;
}

GtsResourceHandle GtsFrameGraph::resolveHandle(GtsResourceHandle handle, uint32_t imageIndex) const
{
    return std::find(swapchainHandles.begin(), swapchainHandles.end(), handle) != swapchainHandles.end()
               ? getSwapchainHandle(imageIndex)
               : handle;
}

// ── Stage registration ────────────────────────────────────────────────────

void GtsFrameGraph::addStage(std::unique_ptr<GtsRenderStage> stage)
{
    stages.push_back(std::move(stage));
}

void GtsFrameGraph::clear()
{
    stages.clear();
    resources.clear();
    swapchainHandles.clear();
    accesses.clear();
    compiledOrder.clear();
    barriers.clear();
    dataBlackboard.clear();
    compiled = false;
}

// ── Access declaration ────────────────────────────────────────────────────

void GtsFrameGraph::declareRead(GtsRenderStage&      stage,
                                GtsResourceHandle    handle,
                                VkPipelineStageFlags stageMask,
                                VkAccessFlags        accessMask,
                                VkImageLayout        expectedLayout)
{
    StageAccess acc{};
    acc.stage    = &stage;
    acc.resource = handle;
    acc.access   = {stageMask, accessMask, expectedLayout};
    acc.isWrite  = false;
    accesses.push_back(acc);
}

void GtsFrameGraph::declareWrite(GtsRenderStage&      stage,
                                 GtsResourceHandle    handle,
                                 VkPipelineStageFlags stageMask,
                                 VkAccessFlags        accessMask,
                                 VkImageLayout        requiredLayout)
{
    StageAccess acc{};
    acc.stage    = &stage;
    acc.resource = handle;
    acc.access   = {stageMask, accessMask, requiredLayout};
    acc.isWrite  = true;
    accesses.push_back(acc);
}

// ── Resource accessors ────────────────────────────────────────────────────

// ── Compile ───────────────────────────────────────────────────────────────

void GtsFrameGraph::compile()
{
    if (compiled)
        throw std::logic_error("GtsFrameGraph: clear before compiling again");
    accesses.clear();
    compiledOrder.clear();
    barriers.clear();
    // 1. Call declareResources on all stages.
    for (auto& stage : stages)
        stage->declareResources(*this);

    const uint32_t n = static_cast<uint32_t>(stages.size());

    // 2. Build dependency graph (Kahn's algorithm).
    std::unordered_map<GtsRenderStage*, uint32_t> stageIdx;
    for (uint32_t i = 0; i < n; ++i)
        stageIdx[stages[i].get()] = i;

    // Group accesses by resource.
    // Each write starts a new version. A read consumes the most recent version,
    // and the next writer must wait for all readers of that version.
    struct Dependencies
    {
        uint32_t              writer = UINT32_MAX;
        std::vector<uint32_t> readers;
    };
    std::vector<Dependencies> dependencies(resources.size());

    // Build adjacency: writer → reader dependency.
    std::vector<std::vector<uint32_t>>      adj(n);
    std::vector<uint32_t>                   inDegree(n, 0);
    std::set<std::pair<uint32_t, uint32_t>> edgeSet;
    const auto                              addDependency = [&](const uint32_t before, const uint32_t after)
    {
        if (before != UINT32_MAX && before != after && edgeSet.emplace(before, after).second)
        {
            adj[before].push_back(after);
            ++inDegree[after];
        }
    };
    for (const auto& acc : accesses)
    {
        const auto index   = stageIdx.at(acc.stage);
        auto&      version = dependencies.at(acc.resource);
        // writer → readers
        addDependency(version.writer, index);
        if (!acc.isWrite)
        {
            if (version.writer == UINT32_MAX && resources[acc.resource].currentLayout == VK_IMAGE_LAYOUT_UNDEFINED)
                throw std::logic_error("GtsFrameGraph: read before first write in " + acc.stage->getName());
            version.readers.push_back(index);
            continue;
        }

        // Serialize multiple writers to the same resource in registration order.
        for (const auto reader : version.readers)
            addDependency(reader, index);
        version.readers.clear();
        version.writer = index;
    }

    // Host uploads must finish before any command recorder resolves its view resources.
    for (uint32_t host = 0; host < n; ++host)
    {
        if (stages[host]->execution != GtsRenderStage::Execution::HostPreparation)
            continue;
        for (uint32_t gpu = 0; gpu < n; ++gpu)
            if (stages[gpu]->execution == GtsRenderStage::Execution::GpuCommands)
                addDependency(host, gpu);
    }

    // BFS topological sort.
    std::queue<uint32_t> q;
    for (uint32_t i = 0; i < n; ++i)
        if (inDegree[i] == 0)
            q.push(i);

    compiledOrder.clear();
    while (!q.empty())
    {
        uint32_t cur = q.front();
        q.pop();
        compiledOrder.push_back(cur);
        for (uint32_t next : adj[cur])
            if (--inDegree[next] == 0)
                q.push(next);
    }

    if (compiledOrder.size() != n)
        throw std::runtime_error("GtsFrameGraph: cycle detected in render stage dependencies");

    // 3. Pre-compute barrier points between stages.
    //    Track layout per resource using registration-order initial layouts.
    struct AccessHistory
    {
        GtsResourceAccess scope{};
        bool              hasWriter = false;
    };
    std::vector<AccessHistory> previous(resources.size());
    for (size_t i = 0; i < resources.size(); ++i)
        previous[i].scope.layout = resources[i].currentLayout;

    for (uint32_t orderIdx = 0; orderIdx < compiledOrder.size(); ++orderIdx)
    {
        const auto& stage = stages[compiledOrder[orderIdx]];
        for (const auto& acc : accesses)
        {
            if (acc.stage != stage.get())
                continue;
            auto&       history = previous[acc.resource];
            auto&       prior   = history.scope;
            const auto& next    = acc.access;

            // Insert a barrier only if there is an explicit layout change needed
            // (not from UNDEFINED — render passes handle their own initial transitions).
            // Writes also need synchronization when the image stays in the same layout.
            // Determine source sync from aspect type.
            // Use the declared accesses instead, including shader reads before reuse.
            const bool layoutChange = prior.layout != next.layout;
            if (prior.layout != VK_IMAGE_LAYOUT_UNDEFINED && (layoutChange || acc.isWrite || history.hasWriter))
            {
                barriers.push_back(
                    {acc.resource,
                     next.layout,
                     prior.stageMask ? prior.stageMask : VkPipelineStageFlags{VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT},
                     prior.accessMask,
                     next.stageMask,
                     next.accessMask,
                     orderIdx});
            }

            // Accumulate readers until the next overwrite. Keep the producer
            // in scope for consumers at different pipeline stages.
            if (acc.isWrite)
                history = {next, true};
            else
            {
                prior.stageMask |= next.stageMask;
                prior.accessMask |= next.accessMask;
                prior.layout = next.layout;
            }
        }
    }

    // 4. Allocate transient resources.
    // The graph now tracks imported images only; allocation stays with their owners.
    compiled = true;
}

// ── Execute ───────────────────────────────────────────────────────────────

void GtsFrameGraph::execute(VkCommandBuffer cmd, uint32_t imageIndex, uint32_t currentFrame)
{
    if (!compiled)
        throw std::logic_error("GtsFrameGraph: compile before execution");
    lastCpuMetrics                     = {};
    const Clock::time_point graphStart = Clock::now();

    try
    {
        // Reset swapchain resource layouts — they start UNDEFINED each frame from
        // the frame graph's perspective (the render pass initialLayout handles the
        // actual transition from whatever the GPU left the image in).
        for (auto h : swapchainHandles)
            resources[h].currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        for (uint32_t orderIdx = 0; orderIdx < static_cast<uint32_t>(compiledOrder.size()); ++orderIdx)
        {
            uint32_t si = compiledOrder[orderIdx];

            // Insert pre-computed barriers for this stage.
            const Clock::time_point barrierStart = Clock::now();
            for (const auto& bp : barriers)
            {
                if (bp.stageIndex != orderIdx)
                    continue;

                GtsResourceHandle      resolvedHandle = resolveHandle(bp.handle, imageIndex);
                GtsFrameGraphResource& res            = resources[resolvedHandle];

                VkImageMemoryBarrier barrier{};
                barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                barrier.oldLayout                       = res.currentLayout;
                barrier.newLayout                       = bp.newLayout;
                barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
                barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
                barrier.image                           = res.image;
                barrier.subresourceRange.aspectMask     = res.aspectMask;
                barrier.subresourceRange.baseMipLevel   = 0;
                barrier.subresourceRange.levelCount     = 1;
                barrier.subresourceRange.baseArrayLayer = 0;
                barrier.subresourceRange.layerCount     = 1;
                barrier.srcAccessMask                   = bp.srcAccessMask;
                barrier.dstAccessMask                   = bp.dstAccessMask;

                vkCmdPipelineBarrier(cmd, bp.srcStageMask, bp.dstStageMask, 0, 0, nullptr, 0, nullptr, 1, &barrier);

                res.currentLayout = bp.newLayout;
            }
            const Clock::time_point barrierEnd = Clock::now();
            lastCpuMetrics.barrierCpuMs += elapsedMs(barrierStart, barrierEnd);

            const bool timeGpu = timestampManager && stages[si]->execution == GtsRenderStage::Execution::GpuCommands;
            if (timeGpu)
                timestampManager->beginStage(cmd, currentFrame, stages[si]->getName());

            const Clock::time_point stageStart = Clock::now();
            stages[si]->record(cmd, *this, imageIndex, currentFrame);
            const Clock::time_point stageEnd = Clock::now();
            {
                const auto& stageName  = stages[si]->getName();
                const float durationMs = elapsedMs(stageStart, stageEnd);
                if (stageName == "SceneRenderStage")
                    lastCpuMetrics.sceneRecordCpuMs += durationMs;
                else if (stageName == "ParticleRenderStage")
                    lastCpuMetrics.particleRecordCpuMs += durationMs;
                else if (stageName == "UiRenderStage")
                    lastCpuMetrics.uiRecordCpuMs += durationMs;
                else if (stageName == "EditorPreviewSceneRenderStage")
                    lastCpuMetrics.editorPreviewSceneRecordCpuMs += durationMs;
                else if (stageName == "EditorPreviewParticleRenderStage")
                    lastCpuMetrics.editorPreviewParticleRecordCpuMs += durationMs;
                else if (stageName == "SceneOutputStage")
                    lastCpuMetrics.upscaleRecordCpuMs += durationMs;
                else
                    lastCpuMetrics.otherRecordCpuMs += durationMs;
            }

            if (timeGpu)
                timestampManager->endStage(cmd, currentFrame, stages[si]->getName());

            // Update layout tracking for all write accesses of this stage.
            for (const auto& acc : accesses)
            {
                if (acc.stage != stages[si].get() || !acc.isWrite)
                    continue;
                GtsResourceHandle resolvedHandle        = resolveHandle(acc.resource, imageIndex);
                resources[resolvedHandle].currentLayout = acc.access.layout;
            }
        }
    }
    catch (...)
    {
        dataBlackboard.clear();
        throw;
    }
    dataBlackboard.clear();
    const Clock::time_point graphEnd = Clock::now();
    lastCpuMetrics.totalCpuMs        = elapsedMs(graphStart, graphEnd);
}

// ── Barrier insertion ─────────────────────────────────────────────────────

// ── Transient resource allocation ─────────────────────────────────────────

// ── Cleanup ───────────────────────────────────────────────────────────────

GtsFrameGraph::~GtsFrameGraph()
{
    stages.clear();
}

void GtsFrameGraph::setTimestampManager(VulkanTimestampManager* manager)
{
    timestampManager = manager;
}

const GtsFrameGraphCpuMetrics& GtsFrameGraph::getLastCpuMetrics() const
{
    return lastCpuMetrics;
}

GtsFrameGraph::GtsFrameGraph() = default;
