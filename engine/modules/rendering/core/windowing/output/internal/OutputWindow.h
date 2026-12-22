#pragma once

#include "GlmConfig.h"

#include <string>
#include <vector>

#include "ITextClipboard.h"
#include "OutputWindowConfig.h"
#include "GraphicsMonitorInfo.h"

class GtsPlatformEventBus;

class OutputWindow : public ITextClipboard
{
    protected:
    explicit OutputWindow(const OutputWindowConfig& config, GtsPlatformEventBus& eventBus);

    OutputWindowConfig config;
    // Required borrow; the event bus outlives this window.
    GtsPlatformEventBus& eventBus;

    public:
    ~OutputWindow() override;

    // misc methods
    virtual bool                             shouldClose() const                    = 0;
    virtual glm::dvec2                       pollEvents(bool relativeMouse)         = 0;
    virtual void                             getSize(int& width, int& height) const = 0;
    virtual WindowSettings                   getRuntimeSettings() const             = 0;
    virtual void*                            getWindow() const                      = 0;
    virtual std::vector<GraphicsMonitorInfo> getAvailableMonitors() const;

    // Borderless fullscreen toggle — saves and restores windowed state.
    // No-op default allows platforms that don't support fullscreen to compile.
    virtual void setWindowed();
    virtual void setBorderlessFullscreen();
    virtual void setFullscreen();
    virtual void setWindowMode(WindowMode mode);
    virtual void setWindowSize(int width, int height);
    virtual void
    applyWindowSettings(int width, int height, WindowMode mode, int monitorIndex, const std::string& monitorName = {});
};
