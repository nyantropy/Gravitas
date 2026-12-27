#include "RenderPipeline.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "FrustumCuller.h"
#include "LightingFrameData.h"
#include "ModelFrameExtraction.h"

namespace
{
    struct ShadowFrustum
    {
        FrustumPlanes planes;
        uint32_t      bit;
    };

    template <class Draw>
    void cullModelDraws(std::vector<Draw>&                  draws,
                        const std::optional<FrustumPlanes>& camera,
                        std::span<const ShadowFrustum>      shadows)
    {
        // Extraction emits all primitives of each occurrence together, starting at zero.
        bool     visible = true;
        uint32_t faces   = 0;
        auto     next    = draws.begin();
        for (auto draw = draws.begin(); draw != draws.end(); ++draw)
        {
            if (draw->primitiveIndex == 0)
            {
                const auto bounds = modelWorldBounds(*draw);
                visible = !camera || !bounds.valid || FrustumCuller::isVisible(*camera, bounds.min, bounds.max);
                faces   = 0;
                for (const auto& shadow : shadows)
                    if (!bounds.valid || FrustumCuller::isVisible(shadow.planes, bounds.min, bounds.max))
                        faces |= shadow.bit;
            }
            const auto& material = draw->material;
            const bool  solid    = material.shaderFamily == MaterialShaderFamily::StandardSurface &&
                                   material.renderState.alphaMode == MaterialAlphaMode::Opaque &&
                                   material.renderState.depthWrite;
            draw->shadowFaces    = solid ? faces : 0;
            draw->cameraVisible  = visible;
            // Morph uploads start at primitive zero, even if only later primitives cast.
            if (!visible && !faces)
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
    if (!snapshot.cameraViewID || (frame.staticDraws.empty() && frame.skinnedDraws.empty()))
        return frame;

    using namespace gts::rendering;
    std::array<ShadowFrustum, ShadowMapCount * ShadowFaceCount> frustums;
    size_t                                                      count = 0;
    if (!snapshot.cameraUploads.empty())
    {
        const auto& maps = snapshot.cameraUploads.front().shadowMaps;
        for (size_t slot = 0; slot < maps.size(); ++slot)
            for (size_t face = 0; face < maps[slot].size(); ++face)
                frustums[count++] = {FrustumCuller::extractPlanesFromMatrix(maps[slot][face].viewProjection),
                                     1u << (slot * ShadowFaceCount + face)};
    }
    const auto shadows = std::span(frustums).first(count);
    cullModelDraws(frame.staticDraws, snapshot.cullingFrustum, shadows);
    cullModelDraws(frame.skinnedDraws, snapshot.cullingFrustum, shadows);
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
