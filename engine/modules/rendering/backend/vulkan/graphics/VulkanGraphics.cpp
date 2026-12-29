#include "VulkanGraphics.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "GraphicsConstants.h"

// window manager include
#include "WindowManager.h"
#include "WindowManagerConfig.h"

// Vulkan Context include
#include "VulkanContext.h"
#include "VulkanContextConfig.h"

// output window includes
#include "OutputWindowConfig.h"
#include "GLFWOutputWindow.h"

// renderer includes
#include "RendererConfig.h"
#include "ForwardRenderer.h"
#include "RenderResourceManager.h"

#include "VulkanBackendContext.h"

#include "GraphicsConfig.h"
#include "GtsPlatformEventBus.h"
#include "SubscriptionToken.h"
#include "GtsEventTypes.h"
#include "IGtsGraphicsModule.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

#include "VulkanResult.h"

GtsPlatformEventBus& VulkanGraphics::getEventBus()
{
    return eventBus;
}

VulkanGraphics::VulkanGraphics(const GraphicsConfig& inConfig, gts::JobSystem& jobs)
    : config(inConfig), requested(inConfig.settings)
{
    const std::string error = validateGraphicsSettings(requested);
    if (!error.empty())
        throw std::invalid_argument(error);

    if (!config.startup.headless)
    {
        // create a new output window wrapped in a window manager

        WindowManagerConfig wmConfig;
        wmConfig.windowBackend   = WindowBackend::GLFW;
        wmConfig.window.settings = requested.window;
        wmConfig.window.title    = config.windowTitle;
        windowManager            = std::make_unique<WindowManager>(wmConfig, eventBus);
    }
    Extent2D output{static_cast<uint32_t>(requested.window.width), static_cast<uint32_t>(requested.window.height)};
    if (windowManager)
    {
        int width  = 0;
        int height = 0;
        windowManager->getOutputWindow()->getSize(width, height);
        output = {static_cast<uint32_t>(std::max(1, width)), static_cast<uint32_t>(std::max(1, height))};
    }
    const auto initialExtent = resolveRenderExtent(requested.rendering.resolution, output);
    if (!initialExtent)
        throw std::invalid_argument("Render resolution cannot be resolved for this output");
    renderExtent = *initialExtent;
    {
        // create a concrete Vulkan Context object and backend dependency context

        VulkanContextConfig vcConfig;
        vcConfig.enableValidationLayers = config.startup.enableValidationLayers;
        vcConfig.enableSurfaceSupport   = !config.startup.headless;
        vcConfig.renderWidth            = renderExtent.width;
        vcConfig.renderHeight           = renderExtent.height;
        vcConfig.presentModePreference  = requested.presentation.mode;

        if (!config.startup.headless)
        {
            uint32_t     glfwExtensionCount = 0;
            const char** glfwExtensions     = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
            if (glfwExtensions == nullptr || glfwExtensionCount == 0)
                throw std::runtime_error("GLFW did not provide the required Vulkan instance extensions");
            vcConfig.vulkanInstanceExtensions =
                std::vector<const char*>(glfwExtensions, glfwExtensions + glfwExtensionCount);
            vcConfig.outputWindowPtr = windowManager->getOutputWindow();
        }

        vContext       = std::make_unique<VulkanContext>(vcConfig);
        backendContext = std::make_unique<VulkanBackendContext>(*vContext);

        if (config.startup.headless)
        {
            std::cout << "Running in headless mode" << std::endl;
            std::cout << "Headless output resolution: " << renderExtent.width << "x" << renderExtent.height
                      << std::endl;
        }
        else
        {
            std::cout << "Running in windowed mode" << std::endl;
        }
    }
    if (!supportsRenderExtent(renderExtent))
        throw std::invalid_argument("Render resolution exceeds device limits");
    {
        // create the forward renderer

        RendererConfig rConfig;
        rConfig.headless = config.startup.headless;
        rConfig.hdrSceneColor = config.startup.hdrSceneColor;
        rConfig.internalScalingEnabled =
            !config.startup.headless && requested.rendering.resolution.mode != RenderResolutionMode::MatchOutput;
        rConfig.renderWidth                  = renderExtent.width;
        rConfig.renderHeight                 = renderExtent.height;
        rConfig.maxScreenshotsPerRun         = config.screenshots.maxScreenshotsPerRun;
        rConfig.minSecondsBetweenScreenshots = config.screenshots.minSecondsBetweenScreenshots;
        rConfig.enableGpuTimestamps          = config.startup.enableGpuTimestamps;
        renderer                             = std::make_unique<ForwardRenderer>(rConfig, *backendContext, eventBus, jobs);
        if (config.startup.headless)
        {
            std::cout << "Headless offscreen format: " << static_cast<int>(backendContext->frameOutputFormat())
                      << std::endl;
        }
    }
    resizeEventToken = eventBus.subscribe<GtsWindowResizeEvent>(
        [this](const GtsWindowResizeEvent& event)
        {
            swapchainRecreatePending = true;
        });
}

// create a new output window wrapped in a window manager

// create a concrete Vulkan Context object and backend dependency context

// create the forward renderer

// whenever the graphics module renders a frame, we poll the window events, and direct
// the draw call to the renderer
void VulkanGraphics::renderFrame(float                          dt,
                                 const SceneRenderInputs&       inputs,
                                 RenderViewportFrame            viewports,
                                 const UiCommandBuffer&         uiBuffer,
                                 const EditorPreviewRenderData& editorPreview,
                                 const GtsFrameStats&           stats)
{
    if (swapchainRecreatePending && !recreateSwapchainResourcesIfPossible())
        return;

    const auto          output   = vContext->getFrameOutputExtent();
    const auto          width    = static_cast<int>(output.width);
    const auto          height   = static_cast<int>(output.height);
    const auto          scene     = renderer->getSceneRenderExtent();
    viewports.outputViewport      = viewports.outputViewport.clampedTo(width, height);
    const auto& viewport          = viewports.outputViewport;
    viewports.sceneRenderViewport = RenderViewportRect::full(scene.width, scene.height);
    if (viewports.constrained)
    {
        const double             scaleX = static_cast<double>(scene.width) / width;
        const double             scaleY = static_cast<double>(scene.height) / height;
        const RenderViewportRect scaled{static_cast<int>(std::round(viewport.x * scaleX)),
                                        static_cast<int>(std::round(viewport.y * scaleY)),
                                        static_cast<int>(std::round(viewport.width * scaleX)),
                                        static_cast<int>(std::round(viewport.height * scaleY))};
        viewports.sceneRenderViewport = scaled.clampedTo(scene.width, scene.height);
    }

    renderer->renderFrame(dt, inputs, viewports, uiBuffer, editorPreview, stats);

    if (renderer->consumeFrameOutputRecreateRequested())
    {
        swapchainRecreatePending = true;
        recreateSwapchainResourcesIfPossible();
    }
}

GtsFrameStats VulkanGraphics::getLastFrameStats() const
{
    return renderer ? renderer->getLastFrameStats() : GtsFrameStats{};
}

texture_id_type VulkanGraphics::ensureEditorPreviewTarget(uint32_t width, uint32_t height)
{
    return renderer ? renderer->ensureEditorPreviewTarget(width, height) : 0;
}

void VulkanGraphics::releaseEditorPreviewTarget()
{
    if (renderer)
        renderer->releaseEditorPreviewTarget();
}

void VulkanGraphics::toggleDebugOverlay()
{
    renderer->toggleDebugOverlay();
}

void VulkanGraphics::cycleDebugOverlayPage()
{
    renderer->cycleDebugOverlayPage();
}

void VulkanGraphics::requestScreenshot(const std::string& outputDirectory)
{
    renderer->requestScreenshot(outputDirectory);
}

void VulkanGraphics::waitIdle()
{
    if (backendContext)
        requireVulkanSuccess(vkDeviceWaitIdle(backendContext->device()), "failed to wait for the Vulkan device");
}

ITextClipboard* VulkanGraphics::textClipboard()
{
    return windowManager ? windowManager->getOutputWindow() : nullptr;
}

glm::dvec2 VulkanGraphics::pollWindowEvents(bool relativeMouse)
{
    return windowManager ? windowManager->getOutputWindow()->pollEvents(relativeMouse) : glm::dvec2{};
}

void VulkanGraphics::shutdown()
{
    if (!backendContext)
        return;
    // ForwardRenderer waits and reports failures before destroying frame resources.
    resizeEventToken = {};

    renderer.reset();
    backendContext.reset();
    vContext.reset();
    windowManager.reset();
}

bool VulkanGraphics::isWindowOpen() const
{
    if (!windowManager)
        return true;
    return !windowManager->getOutputWindow()->shouldClose();
}

RenderViewportRect VulkanGraphics::sceneOutputViewport(RenderViewportRect viewport, int width, int height) const
{
    const auto& resolution = requested.rendering.resolution;
    if (resolution.mode != RenderResolutionMode::Fixed || viewport.width != width || viewport.height != height)
        return viewport;

    // A fixed image is fitted to the window. An explicit editor viewport always fills its pane.
    const auto   extent = resolution.fixedExtent;
    const double aspect = static_cast<double>(extent.width) / extent.height;
    if (width > height * aspect)
    {
        viewport.width = std::max(1, static_cast<int>(std::round(height * aspect)));
        viewport.x     = (width - viewport.width) / 2;
    }
    else
    {
        viewport.height = std::max(1, static_cast<int>(std::round(width / aspect)));
        viewport.y      = (height - viewport.height) / 2;
    }
    return viewport;
}

void VulkanGraphics::getViewportSize(int& width, int& height) const
{
    if (!windowManager)
    {
        width  = static_cast<int>(renderExtent.width);
        height = static_cast<int>(renderExtent.height);
        return;
    }
    windowManager->getOutputWindow()->getSize(width, height);
}

const GraphicsSettings& VulkanGraphics::getRequestedGraphicsSettings() const
{
    return requested;
}

GraphicsRuntimeState VulkanGraphics::getGraphicsRuntimeState() const
{
    GraphicsRuntimeState state;
    if (windowManager)
        state.window = windowManager->getOutputWindow()->getRuntimeSettings();
    const auto output  = vContext->getFrameOutputExtent();
    const auto scene   = renderer->getSceneRenderExtent();
    state.outputExtent = {output.width, output.height};
    state.renderExtent = {scene.width, scene.height};
    if (!config.startup.headless)
    {
        switch (vContext->getFrameOutputPresentMode())
        {
        case VK_PRESENT_MODE_IMMEDIATE_KHR:
            state.presentMode = PresentModePreference::Immediate;
            break;
        case VK_PRESENT_MODE_MAILBOX_KHR:
            state.presentMode = PresentModePreference::Mailbox;
            break;
        default:
            state.presentMode = PresentModePreference::Fifo;
            break;
        }
    }
    state.lighting = requested.rendering.lighting;
    state.pending = swapchainRecreatePending;
    return state;
}

std::vector<GraphicsMonitorInfo> VulkanGraphics::getAvailableMonitors() const
{
    if (!windowManager)
        return {};
    return windowManager->getOutputWindow()->getAvailableMonitors();
}

GraphicsSettingsApplyResult VulkanGraphics::applyGraphicsSettings(const GraphicsSettings& settings)
{
    const std::string error = validateGraphicsSettings(settings);
    if (!error.empty())
        return {GraphicsSettingsApplyStatus::Rejected, error};

    const auto output = vContext->getFrameOutputExtent();
    // Headless output already includes the startup scale. Resolve requests against the same
    // nominal size as startup so lighting-only changes never apply that scale twice.
    const Extent2D reference = config.startup.headless
                                   ? Extent2D{static_cast<uint32_t>(settings.window.width),
                                              static_cast<uint32_t>(settings.window.height)}
                                   : Extent2D{output.width, output.height};
    const auto extent = resolveRenderExtent(settings.rendering.resolution, reference);
    if (!extent)
        return {GraphicsSettingsApplyStatus::Rejected, "Render resolution cannot be resolved"};
    if (!supportsRenderExtent(*extent))
        return {GraphicsSettingsApplyStatus::Rejected, "Render resolution exceeds device limits"};
    if (config.startup.headless && *extent != Extent2D{output.width, output.height})
        return {GraphicsSettingsApplyStatus::Rejected, "Headless output resizing requires restart"};

    const bool windowChanged       = requested.window != settings.window;
    const bool presentationChanged = requested.presentation.mode != settings.presentation.mode;
    const bool scaled              = settings.rendering.resolution.mode != RenderResolutionMode::MatchOutput;
    const bool wasScaled           = requested.rendering.resolution.mode != RenderResolutionMode::MatchOutput;
    const bool targetsChanged      = *extent != renderExtent || (!config.startup.hdrSceneColor && scaled != wasScaled);
    requested                      = settings;

    if (windowChanged && windowManager)
    {
        OutputWindow* window = windowManager->getOutputWindow();
        window->applyWindowSettings(requested.window.width,
                                    requested.window.height,
                                    requested.window.windowMode,
                                    requested.window.monitorIndex,
                                    requested.window.monitorName);
    }

    swapchainRecreatePending = swapchainRecreatePending || windowChanged || presentationChanged;
    if (!config.startup.headless && !swapchainRecreatePending && targetsChanged)
    {
        waitIdle();
        renderExtent = *extent;
        renderer->resizeSceneTargets(renderExtent.width, renderExtent.height, scaled);
    }
    if (!recreateSwapchainResourcesIfPossible())
        return {GraphicsSettingsApplyStatus::Pending, "Waiting for a drawable output"};
    return {GraphicsSettingsApplyStatus::Applied, {}};
}

IResourceProvider* VulkanGraphics::getResourceProvider()
{
    return renderer->getResourceSystem();
}

bool VulkanGraphics::supportsRenderExtent(Extent2D extent) const
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(backendContext->physicalDevice(), &properties);
    return extent.width <= std::min(properties.limits.maxImageDimension2D, properties.limits.maxFramebufferWidth) &&
           extent.height <= std::min(properties.limits.maxImageDimension2D, properties.limits.maxFramebufferHeight);
}

bool VulkanGraphics::recreateSwapchainResourcesIfPossible()
{
    if (config.startup.headless)
    {
        swapchainRecreatePending = false;
        return true;
    }

    if (!swapchainRecreatePending)
        return true;
    int width  = 0;
    int height = 0;
    getViewportSize(width, height);
    if (width <= 0 || height <= 0 || vContext == nullptr || renderer == nullptr)
        return false;

    waitIdle();
    renderer->releaseFrameResources();
    vContext->recreateSwapChain(requested.presentation.mode);
    const auto output = vContext->getFrameOutputExtent();
    const auto extent = resolveRenderExtent(requested.rendering.resolution, {output.width, output.height});
    if (!extent)
        throw std::runtime_error("Cannot resolve render extent after output resize");
    renderExtent = *extent;
    renderer->rebuildFrameResources(renderExtent.width,
                                    renderExtent.height,
                                    requested.rendering.resolution.mode != RenderResolutionMode::MatchOutput);
    swapchainRecreatePending = false;
    return true;
}

VulkanGraphics::~VulkanGraphics() = default;
