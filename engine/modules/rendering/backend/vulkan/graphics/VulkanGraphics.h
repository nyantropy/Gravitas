#pragma once

#include <memory>
#include <cstdint>
#include <string>
#include <vector>
#include "GraphicsConfig.h"
#include "GtsPlatformEventBus.h"
#include "SubscriptionToken.h"
#include "IGtsGraphicsModule.h"

class WindowManager;
class VulkanContext;
class VulkanBackendContext;
class ForwardRenderer;

class VulkanGraphics : public IGtsGraphicsModule
{
    private:
    const GraphicsConfig config;
    GraphicsSettings     requested;
    Extent2D             renderExtent;

    private:
    GtsPlatformEventBus eventBus;
    // the window manager contains the window we render to
    std::unique_ptr<WindowManager> windowManager;

    // the vulkan context, containing all the major vulkan objects needed to actually produce something
    std::unique_ptr<VulkanContext>        vContext;
    std::unique_ptr<VulkanBackendContext> backendContext;

    // the renderer, responsible for the core drawframe function
    std::unique_ptr<ForwardRenderer> renderer;
    SubscriptionToken                resizeEventToken;
    bool                             swapchainRecreatePending = false;

    public:
    GtsPlatformEventBus& getEventBus() override;

    explicit VulkanGraphics(const GraphicsConfig& config);
    ~VulkanGraphics() override;

    // whenever the graphics module renders a frame, we poll the window events, and direct
    // the draw call to the renderer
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
                     const GtsModelFrameData&                modelData = {}) override;

    GtsFrameStats getLastFrameStats() const override;

    texture_id_type ensureEditorPreviewTarget(uint32_t width, uint32_t height) override;

    void releaseEditorPreviewTarget() override;

    void toggleDebugOverlay() override;

    void cycleDebugOverlayPage() override;

    void requestScreenshot(const std::string& outputDirectory = {}) override;

    void waitIdle() override;

    ITextClipboard* textClipboard() override;
    glm::dvec2 pollWindowEvents(bool relativeMouse) override;

    void shutdown() override;

    bool isWindowOpen() const override;

    RenderViewportRect sceneOutputViewport(RenderViewportRect viewport, int width, int height) const override;

    void getViewportSize(int& width, int& height) const override;

    GraphicsSettings getRequestedGraphicsSettings() const override;

    GraphicsRuntimeState getGraphicsRuntimeState() const override;

    std::vector<GraphicsMonitorInfo> getAvailableMonitors() const override;

    GraphicsSettingsApplyResult applyGraphicsSettings(const GraphicsSettings& settings) override;

    IResourceProvider* getResourceProvider() override;

    private:
    bool supportsRenderExtent(Extent2D extent) const;

    bool recreateSwapchainResourcesIfPossible();
};
