#pragma once

#include <chrono>
#include <memory>
#include <vector>

#include "IVisibilityStrategy.h"
#include "RenderCommand.h"
#include "RenderCommandExtractor.h"
#include "RenderExtractionSnapshotBuilder.h"

class ECSWorld;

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

    PipelineMetrics getLastPipelineMetrics() const;

    RenderCommandExtractor&       getExtractor();
    const RenderCommandExtractor& getExtractor() const;

    RenderExtractionSnapshotBuilder& getSnapshotBuilder();
    const RenderExtractionSnapshot&  getLatestSnapshot() const;

    void setVisibilityEnabled(bool enabled);

    bool isVisibilityEnabled() const;

    void setVisibilityFrozen(bool frozen);

    bool isVisibilityFrozen() const;

    void resetSceneState();

    private:
    RenderExtractionSnapshotBuilder      snapshotBuilder;
    std::unique_ptr<IVisibilityStrategy> visibilityStrategy;
    RenderCommandExtractor               extractor;
    PipelineMetrics                      lastPipelineMetrics;
};
