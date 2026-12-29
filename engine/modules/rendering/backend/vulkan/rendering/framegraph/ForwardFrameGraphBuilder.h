#pragma once

#include <vulkan/vulkan.h>

class RenderResourceManager;
namespace gts
{
    class JobSystem;
}
class VulkanBackendContext;
class IFrameOutputTarget;
class Attachment;
class GtsFrameGraph;
class SceneRenderStage;
class ParticleRenderStage;
class UiRenderStage;
struct GtsFrameStats;

struct ForwardFrameGraphBuildConfig
{
    RenderResourceManager& resources;
    gts::JobSystem&            threadPool;
    VulkanBackendContext&  backendContext;
    IFrameOutputTarget&    frameOutputTarget;
    Attachment&            depthAttachment;
    Attachment*            sceneColorAttachment;
    Attachment*            editorPreviewColorAttachment;
    Attachment*            editorPreviewDepthAttachment;
    VkFormat               depthFormat;
    VkExtent2D             sceneRenderExtent;
    GtsFrameStats&         frameStats;
    VkFormat               sceneColorFormat;
    Attachment*            bloomAttachment;
    bool                   debugOverlayEnabled;
};

struct ForwardFrameGraphStageRefs
{
    SceneRenderStage*    sceneStage    = nullptr;
    ParticleRenderStage* particleStage = nullptr;
    UiRenderStage*       uiStage       = nullptr;
};

class ForwardFrameGraphBuilder
{
    public:
    static ForwardFrameGraphStageRefs build(GtsFrameGraph& graph, const ForwardFrameGraphBuildConfig& config);
};
