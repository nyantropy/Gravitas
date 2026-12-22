#pragma once

#include "GlmConfig.h"

#include <string>
#include <vector>

#include "GtsPlatformEventBus.h"
#include "GtsKeyEvent.h"
#include "GtsFrameStats.h"
#include "GraphicsConfig.h"
#include "GraphicsRuntimeState.h"
#include "GraphicsMonitorInfo.h"
#include "IResourceProvider.h"
#include "EditorPreviewRenderData.h"
#include "ParticleFrameData.h"
#include "RenderCommand.h"
#include "GtsModelFrameData.h"
#include "RenderViewport.h"
#include "UiCommand.h"

class ITextClipboard;

// Engine-facing interface for the graphics module.
// Zero Vulkan, zero GLFW — only engine-facing types.
class IGtsGraphicsModule
{
    public:
    virtual ~IGtsGraphicsModule();

    virtual void                             renderFrame(float                                   dt,
                                                         const std::vector<RenderCommand>&       renderList,
                                                         const MaterialFrameData&                materialFrameData,
                                                         const std::vector<ObjectUploadCommand>& objectUploads,
                                                         const std::vector<CameraUploadCommand>& cameraUploads,
                                                         const ParticleFrameData&                particleData,
                                                         const RenderViewportRect&               sceneViewport,
                                                         const UiCommandBuffer&                  uiBuffer,
                                                         const EditorPreviewRenderData&          editorPreview,
                                                         const GtsFrameStats&                    stats,
                                                         const GtsModelFrameData&                modelData = {}) = 0;
    virtual texture_id_type                  ensureEditorPreviewTarget(uint32_t width, uint32_t height)          = 0;
    virtual void                             releaseEditorPreviewTarget()                                        = 0;
    virtual void                             toggleDebugOverlay()                                                = 0;
    virtual void                             cycleDebugOverlayPage()                                             = 0;
    virtual void                             requestScreenshot(const std::string& outputDirectory = {})          = 0;
    virtual GtsFrameStats                    getLastFrameStats() const                                           = 0;
    virtual void                             waitIdle()                                                          = 0;
    virtual ITextClipboard*                  textClipboard()                                                     = 0;
    virtual glm::dvec2                       pollWindowEvents(bool relativeMouse)                                = 0;
    virtual void                             shutdown()                                                          = 0;
    virtual bool                             isWindowOpen() const                                                = 0;
    virtual float                            getAspectRatio() const                                              = 0;
    virtual void                             getViewportSize(int& width, int& height) const                      = 0;
    virtual GraphicsSettings                 getRequestedGraphicsSettings() const                                = 0;
    virtual GraphicsRuntimeState             getGraphicsRuntimeState() const                                     = 0;
    virtual std::vector<GraphicsMonitorInfo> getAvailableMonitors() const                                        = 0;
    virtual GraphicsSettingsApplyResult      applyGraphicsSettings(const GraphicsSettings& settings)             = 0;
    virtual IResourceProvider*               getResourceProvider()                                               = 0;
    virtual GtsPlatformEventBus&             getEventBus()                                                       = 0;
};
