#include "LightingPreparationStage.h"

#include <vector>

#include "CameraUBO.h"
#include "EditorPreviewRenderData.h"
#include "GtsFrameGraph.h"
#include "RenderCommand.h"
#include "RenderResourceManager.h"

LightingPreparationStage::LightingPreparationStage(RenderResourceManager& resources)
    : GtsRenderStage("LightingPreparationStage", Execution::HostPreparation), resources(resources)
{
}

void LightingPreparationStage::declareResources(GtsFrameGraph&)
{
    // Host writes use the fenced frame slot before submission. No image or GPU dispatch is needed.
}

void LightingPreparationStage::record(VkCommandBuffer, GtsFrameGraph& graph, uint32_t, const uint32_t currentFrame)
{
    uploadLitViews(graph.getData<std::vector<CameraUploadCommand>>(), currentFrame);
    const auto& preview = graph.getData<EditorPreviewRenderData>();
    if (preview.enabled)
        uploadLitViews(preview.cameraUploads, currentFrame);
}

void LightingPreparationStage::uploadLitViews(const std::span<const CameraUploadCommand> views,
                                              const uint32_t                             frameIndex) const
{
    for (const auto& view : views)
    {
        const auto uniforms = makeCameraUbo(view.viewMatrix, view.projMatrix, view.cameraWorldPosition, view.lighting);
        resources.uploadCameraViewFrame(frameIndex, view.cameraViewID, uniforms, view.lighting.environment);
    }
}
