#include "ScenePassInputs.h"

#include "EditorPreviewRenderData.h"
#include "GtsFrameGraph.h"

ScenePassInputs scenePassInputs(const GtsFrameGraph& graph, SceneSource source, VkExtent2D extent)
{
    const auto width  = static_cast<int>(extent.width);
    const auto height = static_cast<int>(extent.height);
    if (source == SceneSource::EditorPreview)
    {
        const auto& preview = graph.getData<EditorPreviewRenderData>();
        return {{preview.renderList,
                 preview.materialFrameData,
                 preview.objectUploads,
                 preview.cameraUploads,
                 preview.particleData,
                 preview.modelFrame},
                preview.viewport.clampedTo(width, height)};
    }
    const auto& viewport = graph.getData<RenderViewportFrame>().sceneRenderViewport;
    return {graph.getData<SceneRenderInputs>(), viewport.clampedTo(width, height)};
}
