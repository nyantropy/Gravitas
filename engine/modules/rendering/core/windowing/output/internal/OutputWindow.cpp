#include "OutputWindow.h"

OutputWindow::OutputWindow(const OutputWindowConfig& config, GtsPlatformEventBus& eventBus)
    : config(config), eventBus(eventBus)
{
}

OutputWindow::~OutputWindow() = default;

std::vector<GraphicsMonitorInfo> OutputWindow::getAvailableMonitors() const
{
    return {};
}

void OutputWindow::setWindowed() {}

void OutputWindow::setBorderlessFullscreen() {}

void OutputWindow::setFullscreen() {}

void OutputWindow::setWindowMode(WindowMode mode)
{
    switch (mode)
    {
    case WindowMode::Windowed:
        setWindowed();
        break;
    case WindowMode::BorderlessFullscreen:
        setBorderlessFullscreen();
        break;
    case WindowMode::Fullscreen:
        setFullscreen();
        break;
    }
}

void OutputWindow::setWindowSize(int width, int height)
{
    config.settings.width  = width;
    config.settings.height = height;
}

void OutputWindow::applyWindowSettings(
    int width, int height, WindowMode mode, int monitorIndex, const std::string& monitorName)
{
    setWindowSize(width, height);
    config.settings.monitorIndex = monitorIndex;
    config.settings.monitorName  = monitorName;
    setWindowMode(mode);
}
