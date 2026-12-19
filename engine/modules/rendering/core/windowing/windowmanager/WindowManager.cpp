#include "WindowManager.h"

#include "GLFWOutputWindow.h"
#include "WindowManagerConfig.h"

WindowManager::WindowManager(const WindowManagerConfig& config, GtsPlatformEventBus& eventBus)
{
    switch (config.windowBackend)
    {
    case WindowBackend::GLFW:
        outputWindow = std::make_unique<GLFWOutputWindow>(config.window, eventBus);
        break;
    }
}

WindowManager::~WindowManager() = default;

OutputWindow* WindowManager::getOutputWindow() const
{
    return outputWindow.get();
}
