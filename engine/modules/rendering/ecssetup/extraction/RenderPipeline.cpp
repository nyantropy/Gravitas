#include "RenderPipeline.h"

#include <utility>

#include "FrustumCuller.h"
#include "ModelFrameExtraction.h"

namespace
{
    template <class Draw> void cullModelDraws(std::vector<Draw>& draws, const FrustumPlanes& frustum)
    {
        // Extraction emits all primitives of each occurrence together, starting at zero.
        bool visible = true;
        auto next    = draws.begin();
        for (auto draw = draws.begin(); draw != draws.end(); ++draw)
        {
            if (draw->primitiveIndex == 0)
            {
                const auto bounds = modelWorldBounds(*draw);
                visible           = !bounds.valid || FrustumCuller::isVisible(frustum, bounds.min, bounds.max);
            }
            if (!visible)
                continue;
            if (draw != next)
                *next = std::move(*draw);
            ++next;
        }
        draws.erase(next, draws.end());
    }
} // namespace

RenderPipeline::RenderPipeline(std::unique_ptr<IVisibilityStrategy> strategy) : visibilityStrategy(std::move(strategy))
{
}

const std::vector<RenderCommand>& RenderPipeline::build(ECSWorld& world)
{
    const auto                t0       = std::chrono::steady_clock::now();
    RenderExtractionSnapshot& snapshot = snapshotBuilder.build(world);
    const auto                t1       = std::chrono::steady_clock::now();

    if (visibilityStrategy)
        visibilityStrategy->filter(snapshot);
    const auto t2 = std::chrono::steady_clock::now();

    const auto& result = extractor.extract(snapshot);

    lastPipelineMetrics.snapshotBuildCpuMs = std::chrono::duration<float, std::milli>(t1 - t0).count();
    lastPipelineMetrics.visibilityCpuMs    = std::chrono::duration<float, std::milli>(t2 - t1).count();

    return result;
}

GtsModelFrameData RenderPipeline::extractModels(ECSWorld& world, IResourceProvider* resources) const
{
    const auto& snapshot = getLatestSnapshot();
    auto        frame    = extractModelFrame(world, snapshot.cameraViewID, resources, snapshot.cameraViewMatrix);
    if (snapshot.cullingFrustum && snapshot.cameraViewID)
    {
        cullModelDraws(frame.staticDraws, *snapshot.cullingFrustum);
        cullModelDraws(frame.skinnedDraws, *snapshot.cullingFrustum);
    }
    return frame;
}

RenderPipeline::PipelineMetrics RenderPipeline::getLastPipelineMetrics() const
{
    return lastPipelineMetrics;
}

const RenderCommandExtractor& RenderPipeline::getExtractor() const
{
    return extractor;
}

RenderExtractionSnapshotBuilder& RenderPipeline::getSnapshotBuilder()
{
    return snapshotBuilder;
}

const RenderExtractionSnapshot& RenderPipeline::getLatestSnapshot() const
{
    return snapshotBuilder.getLatestSnapshot();
}

void RenderPipeline::setVisibilityEnabled(bool enabled)
{
    if (visibilityStrategy)
        visibilityStrategy->setEnabled(enabled);
}

void RenderPipeline::setVisibilityFrozen(bool frozen)
{
    if (!visibilityStrategy)
        return;

    if (visibilityStrategy->isFrozen() != frozen)
        visibilityStrategy->toggleFreeze();
}

void RenderPipeline::resetSceneState()
{
    snapshotBuilder.resetSceneState();
    extractor.reset();
    if (visibilityStrategy)
        visibilityStrategy->resetCache();
    lastPipelineMetrics = {};
}
