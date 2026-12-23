#include "GtsPlatform.h"

#include "GraphicsBackendRegistry.h"
#include "GraphicsConfig.h"
#include "GtsKeyEvent.h"
#include "GtsPlatformEventBus.h"
#include "GtsEventTypes.h"
#include "IGtsGraphicsModule.h"
#include "InputSnapshot.h"
#include "VulkanBackendInstaller.h"

GtsPlatform::GtsPlatform(const GraphicsConfig& config) : inputWriter(inputManager)
{
    // registered graphics backends installed before platform creation
    gts::rendering::GraphicsBackendRegistry registry;
    gts::rendering::installVulkanGraphicsBackend(registry);
    graphicsModule = registry.create(config);

    keyEventToken = graphicsModule->getEventBus().subscribe<GtsKeyEvent>(
        [this](const GtsKeyEvent& event)
        {
            if (event.textCodepoint != 0)
                inputWriter.onTextInput(event.textCodepoint);
            else
                inputWriter.onKeyEvent(event.key, event.pressed, event.mods);
        });
    mouseButtonEventToken = graphicsModule->getEventBus().subscribe<GtsMouseButtonEvent>(
        [this](const GtsMouseButtonEvent& event)
        {
            inputWriter.onMouseButtonEvent(event.button, event.pressed, event.mods);
        });
    cursorPositionEventToken = graphicsModule->getEventBus().subscribe<GtsCursorPositionEvent>(
        [this](const GtsCursorPositionEvent& event)
        {
            inputWriter.onCursorPositionEvent(event.x, event.y);
        });
    scrollEventToken = graphicsModule->getEventBus().subscribe<GtsScrollEvent>(
        [this](const GtsScrollEvent& event)
        {
            inputWriter.onScrollEvent(event.x, event.y);
        });
}

GtsPlatform::~GtsPlatform() = default;

void GtsPlatform::beginFrame(std::span<const std::string_view> keyboardActions)
{
    inputWriter.beginFrame();
    const auto motion = graphicsModule->pollWindowEvents(bindingRegistry.relativeMouseRequested());
    graphicsModule->getEventBus().dispatch();
    bindingRegistry.update(InputSnapshot{&inputManager}, motion, keyboardActions);
}

IGtsGraphicsModule& GtsPlatform::graphics()
{
    return *graphicsModule;
}

InputBindingRegistry& GtsPlatform::inputBindings()
{
    return bindingRegistry;
}
