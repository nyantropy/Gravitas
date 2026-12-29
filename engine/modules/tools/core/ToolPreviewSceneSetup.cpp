#include "ToolPreviewSceneSetup.h"
#include "EditorPreviewRenderData.h"
#include "RenderPipeline.h"
#include "GtsStaticVertex.h"
#include "ToolExecutionInputs.h"
#include "TransformSceneFeature.h"

namespace gts::tools
{
    void installPreviewScene(ECSWorld& world, const ToolPreviewInputs& inputs)
    {
        const auto& execution = inputs.execution;
        gts::transform::installTransformFeature(world, execution.defaultSelection, execution.preparation);
        inputs.renderer.install(world, execution);
    }

    EditorPreviewRenderData
    extractPreview(ECSWorld& world, RenderPipeline& pipeline, const RenderViewportRect& viewport)
    {
        EditorPreviewRenderData data;
        data.enabled           = true;
        data.viewport          = viewport;
        data.renderList        = pipeline.build(world, {.bloomEnabled = false, .shadowQuality = ShadowQuality::Off});
        const auto& snapshot   = pipeline.getLatestSnapshot();
        data.materialFrameData = snapshot.materialFrameData;
        data.objectUploads     = snapshot.objectUploads;
        data.cameraUploads     = snapshot.cameraUploads;
        return data;
    }

    void appendPreviewGridLine(std::vector<GtsStaticVertex>& vertices,
                               std::vector<uint32_t>&        indices,
                               glm::vec3                     a,
                               glm::vec3                     b,
                               float                         thickness,
                               glm::vec3                     color)
    {
        glm::vec3 direction = b - a;
        if (glm::dot(direction, direction) <= 0.000001f)
            return;
        direction        = glm::normalize(direction);
        glm::vec3 normal = glm::normalize(glm::cross(direction, glm::vec3(0.0f, 1.0f, 0.0f)));
        normal *= thickness * 0.5f;

        const uint32_t base = static_cast<uint32_t>(vertices.size());
        vertices.push_back({.pos = a - normal, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 0.0f}});
        vertices.push_back({.pos = a + normal, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 0.0f}});
        vertices.push_back({.pos = b - normal, .color = glm::vec4(color, 1.0f), .texCoord = {0.0f, 1.0f}});
        vertices.push_back({.pos = b + normal, .color = glm::vec4(color, 1.0f), .texCoord = {1.0f, 1.0f}});
        indices.insert(indices.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
    }
} // namespace gts::tools
