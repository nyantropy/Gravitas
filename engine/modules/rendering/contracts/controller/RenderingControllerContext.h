#pragma once

#include "EcsControllerContext.h"
#include "RenderViewport.h"

class IResourceProvider;
class IUiResourceProvider;

namespace gts::rendering
{
    struct RenderingControllerContext
    {
        // Optional frame borrows; never retain or adopt these services.
        IResourceProvider*   resources                = nullptr;
        IUiResourceProvider* uiResources              = nullptr;
        RenderViewportRect   window;
        RenderViewportRect   sceneViewport;
    };

    const RenderingControllerContext& controllerContext(const EcsControllerContext& ctx);
    RenderingControllerContext&       controllerContext(EcsControllerContext& ctx);
} // namespace gts::rendering
