#include "RenderPipeline.h"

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

RenderPipeline::PipelineMetrics RenderPipeline::getLastPipelineMetrics() const
{
    return lastPipelineMetrics;
}

RenderCommandExtractor& RenderPipeline::getExtractor()
{
    return extractor;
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

bool RenderPipeline::isVisibilityEnabled() const
{
    return visibilityStrategy ? visibilityStrategy->isEnabled() : true;
}

void RenderPipeline::setVisibilityFrozen(bool frozen)
{
    if (!visibilityStrategy)
        return;

    if (visibilityStrategy->isFrozen() != frozen)
        visibilityStrategy->toggleFreeze();
}

bool RenderPipeline::isVisibilityFrozen() const
{
    return visibilityStrategy ? visibilityStrategy->isFrozen() : false;
}

void RenderPipeline::resetSceneState()
{
    snapshotBuilder.resetSceneState();
    extractor.reset();
    if (visibilityStrategy)
        visibilityStrategy->resetCache();
    lastPipelineMetrics = {};
}
