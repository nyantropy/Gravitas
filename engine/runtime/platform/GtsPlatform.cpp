#include "GtsPlatform.h"

#include "GraphicsBackendRegistry.h"
#include "GraphicsConfig.h"
#include "GtsKeyEvent.h"
#include "GtsPlatformEventBus.h"
#include "GtsEventTypes.h"
#include "IGtsGraphicsModule.h"
#include "InputSnapshot.h"
#include "VulkanBackendInstaller.h"

#include <system_error>
#include <thread>

#if defined(__linux__)
#include <cerrno>
#include <sched.h>
#include <vector>
#elif defined(_WIN32)
#include <bit>
#include <windows.h>
#endif

std::uint32_t GtsPlatform::jobWorkerCount()
{
    auto capacity = std::thread::hardware_concurrency();
#if defined(__linux__)
    // Workers inherit the calling thread's affinity. The kernel mask can exceed CPU_SETSIZE.
    std::vector<cpu_set_t> mask(1);
    while (sched_getaffinity(0, mask.size() * sizeof(cpu_set_t), mask.data()) != 0)
    {
        if (errno != EINVAL)
            throw std::system_error(errno, std::generic_category(), "sched_getaffinity");
        mask.resize(mask.size() * 2);
    }
    capacity = static_cast<unsigned>(CPU_COUNT_S(mask.size() * sizeof(cpu_set_t), mask.data()));
#elif defined(_WIN32)
    DWORD_PTR processMask = 0;
    DWORD_PTR systemMask  = 0;
    if (!GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask))
        throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "GetProcessAffinityMask");
    // A process spanning multiple processor groups may have no single mask.
    if (processMask)
        capacity = static_cast<unsigned>(std::popcount(processMask));
#endif
    return capacity > 1 ? capacity - 1 : 0;
}

GtsPlatform::GtsPlatform(const GraphicsConfig& config, gts::JobSystem& jobs) : inputWriter(inputManager)
{
    // registered graphics backends installed before platform creation
    gts::rendering::GraphicsBackendRegistry registry;
    gts::rendering::installVulkanGraphicsBackend(registry);
    graphicsModule = registry.create(config, jobs);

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
