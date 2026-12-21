#pragma once
#include "UiCommand.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>
#include "RendererConfig.h"
#include "RenderCommand.h"
#include "GtsModelFrameData.h"
#include "ParticleFrameData.h"
#include "EditorPreviewRenderData.h"
#include "RenderViewport.h"
#include "GtsFrameStats.h"
#include "GtsFrameGraph.h"
#include "ScreenshotManager.h"

class Attachment;
class IFrameOutputTarget;
class RenderResourceManager;
class FrameManager;
class VulkanTimestampManager;
class ThreadPool;
class VulkanBackendContext;
class GtsPlatformEventBus;
class SceneRenderStage;
class ParticleRenderStage;
class UiRenderStage;

// idea: have an abstract renderer class, so we can implement additional Renderers in the future
// for now we will focus on the simplest rendering technique: forward rendering
// Current integration owns this concrete renderer directly.
class ForwardRenderer
{
    private:
    RendererConfig config;
    // Frame-level resources shared across all stages.
    std::unique_ptr<Attachment>             sceneColorAttachment;
    std::unique_ptr<Attachment>             bloomAttachment;
    std::unique_ptr<Attachment>             depthAttachment;
    std::unique_ptr<Attachment>             editorPreviewColorAttachment;
    std::unique_ptr<Attachment>             editorPreviewDepthAttachment;
    std::unique_ptr<IFrameOutputTarget>     frameOutputTarget;
    std::unique_ptr<RenderResourceManager>  resourceSystem;
    std::unique_ptr<FrameManager>           frameManager;
    std::unique_ptr<VulkanTimestampManager> timestampManager;
    std::unique_ptr<ThreadPool>             threadPool;
    VulkanBackendContext&                   backendContext;

    // Per-frame stats — populated in renderFrame, provided to the blackboard.
    GtsFrameStats frameStats;

    // Raw pointers into the frame graph — set during buildFrameGraph().
    SceneRenderStage*    sceneStage    = nullptr;
    ParticleRenderStage* particleStage = nullptr;
    UiRenderStage*       uiStage       = nullptr;

    // Depth format — resolved once in createDepthAttachment(), reused by
    // buildFrameGraph() and SceneRenderStage.
    // Depth creation is now part of createFrameResources().
    VkFormat   sceneColorFormat = VK_FORMAT_UNDEFINED;
    VkFormat   depthFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D sceneRenderExtent{1, 1};

    // Frame graph — built once in createResources(), executed every frame.
    // Frame setup is now createFrameResources().
    // Declared after frame resources so stages are destroyed before attachments.
    GtsFrameGraph frameGraph;

    // misc variables we need for the draw loop
    const double frameInterval = 1.0 / 30.0;
    double       lastFrameTime = 0.0;

    uint32_t             currentFrame                 = 0;
    bool                 frameOutputRecreateRequested = false;
    bool                 debugOverlayEnabled          = false;
    bool                 screenshotRequested          = false;
    std::string          screenshotOutputDirectory;
    uint32_t             screenshotsTaken           = 0;
    uint32_t             renderedFrameCount         = 0;
    uint32_t             diagnosticFramesLogged     = 0;
    float                secondsSinceLastScreenshot = 1000.0f;
    bool                 maxScreenshotWarningLogged = false;
    bool                 minIntervalWarningLogged   = false;
    ScreenshotManager    screenshotManager;
    GtsPlatformEventBus& eventBus;
    VkSampler            editorPreviewSampler   = VK_NULL_HANDLE;
    texture_id_type      editorPreviewTextureID = 0;
    VkExtent2D           editorPreviewExtent{0, 0};

    static float elapsedMs(std::chrono::steady_clock::time_point start, std::chrono::steady_clock::time_point end);

    bool useInternalScaling() const;

    static RenderViewportRect
    scaleViewportRect(const RenderViewportRect& viewport, VkExtent2D sourceExtent, VkExtent2D targetExtent);

    void uploadObjectData(std::span<const ObjectUploadCommand> uploads);
    void clearFrameGraph();
    void buildFrameGraph();

    void createFrameResources();

    void destroyFrameResources();

    void destroyEditorPreviewTarget();

    bool tryConsumeScreenshotRequest(float dt);

    void logHeadlessFrameDiagnostics(const std::vector<RenderCommand>& renderList) const;

    public:
    ForwardRenderer(RendererConfig config, VulkanBackendContext& backendContext, GtsPlatformEventBus& eventBus);

    ~ForwardRenderer();

    void toggleDebugOverlay();

    void cycleDebugOverlayPage();

    void requestScreenshot(const std::string& outputDirectory = {});

    void setRenderResolution(uint32_t width, uint32_t height);

    VkExtent2D getSceneRenderExtent() const;

    void setInternalScalingEnabled(bool enabled);

    void releaseFrameResources();

    void rebuildFrameResources();

    texture_id_type ensureEditorPreviewTarget(uint32_t width, uint32_t height);

    void releaseEditorPreviewTarget();

    bool consumeFrameOutputRecreateRequested();

    void renderFrame(float                                   dt,
                     const std::vector<RenderCommand>&       renderList,
                     const MaterialFrameData&                materialFrameData,
                     const std::vector<ObjectUploadCommand>& objectUploads,
                     const std::vector<CameraUploadCommand>& cameraUploads,
                     const ParticleFrameData&                particleData,
                     const RenderViewportRect&               sceneViewport,
                     const UiCommandBuffer&                  uiBuffer,
                     const EditorPreviewRenderData&          editorPreview,
                     const GtsFrameStats&                    stats,
                     const GtsModelFrameData&                modelData = {});

    GtsFrameStats getLastFrameStats() const;

    // filler getters, not to be used in the real program
    // The remaining resource-system query is the live backend integration borrow.

    RenderResourceManager* getResourceSystem();
};
