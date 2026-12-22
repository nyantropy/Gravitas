#pragma once

#include <chrono>
#include <memory>
#include <vector>

#include "IVisibilityStrategy.h"
#include "RenderCommand.h"
#include "RenderCommandExtractor.h"
#include "RenderExtractionSnapshotBuilder.h"

class ECSWorld;
class IResourceProvider;
struct GtsModelFrameData;

class RenderPipeline
{
    public:
    // Per-stage timing from the most recent build() call.
    struct PipelineMetrics
    {
        float snapshotBuildCpuMs = 0.0f;
        float visibilityCpuMs    = 0.0f;
    };

    explicit RenderPipeline(std::unique_ptr<IVisibilityStrategy> strategy);

    const std::vector<RenderCommand>& build(ECSWorld& world);

    GtsModelFrameData extractModels(ECSWorld& world, IResourceProvider* resources) const;

    PipelineMetrics getLastPipelineMetrics() const;

    const RenderCommandExtractor& getExtractor() const;

    RenderExtractionSnapshotBuilder& getSnapshotBuilder();
    const RenderExtractionSnapshot&  getLatestSnapshot() const;

    void setVisibilityEnabled(bool enabled);

    void setVisibilityFrozen(bool frozen);

    void resetSceneState();

    private:
    RenderExtractionSnapshotBuilder      snapshotBuilder;
    std::unique_ptr<IVisibilityStrategy> visibilityStrategy;
    RenderCommandExtractor               extractor;
    PipelineMetrics                      lastPipelineMetrics;
};
