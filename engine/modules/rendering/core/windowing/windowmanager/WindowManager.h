#pragma once

#include <memory>

class GtsPlatformEventBus;
class OutputWindow;
struct WindowManagerConfig;

class WindowManager
{
    public:
    WindowManager(const WindowManagerConfig& config, GtsPlatformEventBus& eventBus);
    ~WindowManager();

    OutputWindow* getOutputWindow() const;

    private:
    std::unique_ptr<OutputWindow> outputWindow;
};
