#pragma once

#include "EcsControllerContext.h"

class IResourceProvider;
class IUiResourceProvider;

namespace gts::rendering
{
    struct RenderingControllerContext
    {
        // Optional frame borrows; never retain or adopt these services.
        IResourceProvider*   resources                = nullptr;
        IUiResourceProvider* uiResources              = nullptr;
        float                windowAspectRatio        = 1.0f;
        float                windowPixelWidth         = 1.0f;
        float                windowPixelHeight        = 1.0f;
        float                sceneViewportPixelX      = 0.0f;
        float                sceneViewportPixelY      = 0.0f;
        float                sceneViewportPixelWidth  = 1.0f;
        float                sceneViewportPixelHeight = 1.0f;
        float                sceneViewportAspectRatio = 1.0f;
    };

    const RenderingControllerContext& controllerContext(const EcsControllerContext& ctx);
    RenderingControllerContext&       controllerContext(EcsControllerContext& ctx);
} // namespace gts::rendering
