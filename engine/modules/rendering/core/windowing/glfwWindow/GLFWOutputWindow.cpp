#include "GLFWOutputWindow.h"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "GLFWKeyTranslator.h"
#include "GtsPlatformEventBus.h"
#include "GtsKeyEvent.h"
#include "GtsEventTypes.h"

GLFWOutputWindow::GLFWOutputWindow(OutputWindowConfig config, GtsPlatformEventBus& eventBus)
    : OutputWindow(config, eventBus)
{
    if (glfwInit() != GLFW_TRUE)
        throw std::runtime_error("Failed to initialize GLFW");

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    window.reset(
        glfwCreateWindow(config.settings.width, config.settings.height, config.title.c_str(), nullptr, nullptr));

    GLFWwindow* const glfwWindow = window.get();
    if (glfwWindow == nullptr)
    {
        const char* description = nullptr;
        glfwGetError(&description);
        glfwTerminate();
        throw std::runtime_error(std::string("Failed to create GLFW window") +
                                 (description != nullptr ? std::string(": ") + description : std::string{}));
    }

    glfwSetWindowUserPointer(glfwWindow, this);
    glfwSetFramebufferSizeCallback(glfwWindow, framebufferResizeCallbackStatic);
    glfwSetKeyCallback(glfwWindow, onKeyPressedCallbackStatic);
    glfwSetCharCallback(glfwWindow,
                        [](GLFWwindow* window, unsigned int codepoint)
                        {
                            if (auto* app = static_cast<GLFWOutputWindow*>(glfwGetWindowUserPointer(window)))
                                app->eventBus.emit(GtsKeyEvent{.textCodepoint = static_cast<char32_t>(codepoint)});
                        });
    glfwSetMouseButtonCallback(glfwWindow, onMouseButtonCallbackStatic);
    glfwSetCursorPosCallback(glfwWindow, onCursorPositionCallbackStatic);
    glfwSetScrollCallback(glfwWindow, onScrollCallbackStatic);

    switch (config.settings.windowMode)
    {
    case WindowMode::BorderlessFullscreen:
        setBorderlessFullscreen();
        break;
    case WindowMode::Fullscreen:
        setFullscreen();
        break;
    case WindowMode::Windowed:
        setWindowed();
        break;
    }

    keyTranslator = std::make_unique<GLFWKeyTranslator>();
}

GLFWOutputWindow::~GLFWOutputWindow() = default;

std::string GLFWOutputWindow::readText() const
{
    const char* text = glfwGetClipboardString(window.get());
    return text ? text : "";
}

bool GLFWOutputWindow::writeText(const std::string& text)
{
    // GLFW reports clipboard failures through the per-thread error slot.
    glfwGetError(nullptr);
    glfwSetClipboardString(window.get(), text.c_str());
    return glfwGetError(nullptr) == GLFW_NO_ERROR;
}

void GLFWOutputWindow::WindowDeleter::operator()(GLFWwindow* nativeWindow) const noexcept
{
    glfwDestroyWindow(nativeWindow);
    glfwTerminate();
}

std::vector<GraphicsMonitorInfo> GLFWOutputWindow::getAvailableMonitors() const
{
    std::vector<GraphicsMonitorInfo> result;
    int                              count    = 0;
    GLFWmonitor**                    monitors = glfwGetMonitors(&count);
    GLFWmonitor*                     primary  = glfwGetPrimaryMonitor();

    for (int i = 0; i < count; ++i)
    {
        const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
        int                x    = 0;
        int                y    = 0;
        glfwGetMonitorPos(monitors[i], &x, &y);

        GraphicsMonitorInfo info;
        info.index       = i;
        const char* name = glfwGetMonitorName(monitors[i]);
        info.name        = name != nullptr ? name : ("Monitor " + std::to_string(i + 1));
        info.x           = x;
        info.y           = y;
        info.width       = mode != nullptr ? mode->width : 0;
        info.height      = mode != nullptr ? mode->height : 0;
        info.primary     = monitors[i] == primary;
        result.push_back(std::move(info));
    }

    if (result.empty())
        result.push_back(GraphicsMonitorInfo{});

    return result;
}

void GLFWOutputWindow::applyWindowSettings(
    int width, int height, WindowMode mode, int monitorIndex, const std::string& monitorName)
{
    const std::string requestedMonitorName = monitorName;
    const WindowMode  previousMode         = config.settings.windowMode;
    const int         previousMonitor      = config.settings.monitorIndex;
    config.settings.width                  = std::max(1, width);
    config.settings.height                 = std::max(1, height);

    int                 monitorCount = 0;
    GLFWmonitor** const monitors     = glfwGetMonitors(&monitorCount);
    GLFWmonitor*        monitor      = nullptr;
    config.settings.monitorIndex     = 0;
    config.settings.monitorName.clear();
    if (monitorCount > 0 && monitors != nullptr)
    {
        int selectedIndex = std::clamp(monitorIndex, 0, monitorCount - 1);
        if (!requestedMonitorName.empty())
        {
            for (int i = 0; i < monitorCount; ++i)
            {
                const char* name = glfwGetMonitorName(monitors[i]);
                if (name != nullptr && requestedMonitorName == name)
                {
                    selectedIndex = i;
                    break;
                }
            }
        }
        config.settings.monitorIndex = selectedIndex;
        monitor                      = monitors[selectedIndex];
        const char* name             = glfwGetMonitorName(monitor);
        config.settings.monitorName  = name == nullptr ? std::string{} : std::string{name};
    }
    else
    {
        monitor = glfwGetPrimaryMonitor();
    }

    GLFWwindow* const gw = window.get();
    switch (mode)
    {
    case WindowMode::Windowed:
    {
        const int targetWidth  = std::max(1, config.settings.width);
        const int targetHeight = std::max(1, config.settings.height);
        glfwSetWindowAttrib(gw, GLFW_DECORATED, GLFW_TRUE);
        glfwSetWindowAttrib(gw, GLFW_RESIZABLE, GLFW_TRUE);

        int workX = 0;
        int workY = 0;
        int workW = targetWidth;
        int workH = targetHeight;
        if (monitor != nullptr)
            glfwGetMonitorWorkarea(monitor, &workX, &workY, &workW, &workH);

        int frameLeft   = 0;
        int frameTop    = 0;
        int frameRight  = 0;
        int frameBottom = 0;
        glfwGetWindowFrameSize(gw, &frameLeft, &frameTop, &frameRight, &frameBottom);

        int x = savedX;
        int y = savedY;
        if (previousMode != WindowMode::Windowed || previousMonitor != config.settings.monitorIndex)
        {
            x = workX + (workW - (targetWidth + frameLeft + frameRight)) / 2 + frameLeft;
            y = workY + (workH - (targetHeight + frameTop + frameBottom)) / 2 + frameTop;
        }

        const int minX = workX + frameLeft;
        const int minY = workY + frameTop;
        const int maxX = workX + workW - frameRight - targetWidth;
        const int maxY = workY + workH - frameBottom - targetHeight;
        x              = std::clamp(x, minX, std::max(minX, maxX));
        y              = std::clamp(y, minY, std::max(minY, maxY));

        glfwSetWindowMonitor(gw, nullptr, x, y, targetWidth, targetHeight, 0);
        savedX                     = x;
        savedY                     = y;
        config.settings.windowMode = WindowMode::Windowed;

        break;
    }
    case WindowMode::BorderlessFullscreen:
    case WindowMode::Fullscreen:
    {
        if (monitor == nullptr)
            return;
        const GLFWvidmode* videoMode = glfwGetVideoMode(monitor);
        if (videoMode == nullptr)
            return;
        if (config.settings.windowMode == WindowMode::Windowed)
            glfwGetWindowPos(gw, &savedX, &savedY);

        const bool borderless = mode == WindowMode::BorderlessFullscreen;
        int        monitorX   = 0;
        int        monitorY   = 0;
        if (borderless)
            glfwGetMonitorPos(monitor, &monitorX, &monitorY);
        const int targetWidth  = borderless ? videoMode->width : config.settings.width;
        const int targetHeight = borderless ? videoMode->height : config.settings.height;
        glfwSetWindowAttrib(gw, GLFW_DECORATED, GLFW_FALSE);
        glfwSetWindowAttrib(gw, GLFW_AUTO_ICONIFY, borderless ? GLFW_FALSE : GLFW_TRUE);
        glfwSetWindowMonitor(gw, monitor, monitorX, monitorY, targetWidth, targetHeight, videoMode->refreshRate);
        config.settings.windowMode = mode;
        break;
    }
    }
}

void GLFWOutputWindow::setWindowed()
{
    applyWindowSettings(config.settings.width,
                        config.settings.height,
                        WindowMode::Windowed,
                        config.settings.monitorIndex,
                        config.settings.monitorName);
}

void GLFWOutputWindow::setBorderlessFullscreen()
{
    applyWindowSettings(config.settings.width,
                        config.settings.height,
                        WindowMode::BorderlessFullscreen,
                        config.settings.monitorIndex,
                        config.settings.monitorName);
}

void GLFWOutputWindow::setFullscreen()
{
    applyWindowSettings(config.settings.width,
                        config.settings.height,
                        WindowMode::Fullscreen,
                        config.settings.monitorIndex,
                        config.settings.monitorName);
}

void GLFWOutputWindow::setWindowMode(WindowMode mode)
{
    applyWindowSettings(
        config.settings.width, config.settings.height, mode, config.settings.monitorIndex, config.settings.monitorName);
}

void GLFWOutputWindow::setWindowSize(int width, int height)
{
    config.settings.width  = std::max(1, width);
    config.settings.height = std::max(1, height);

    GLFWwindow* const gw = window.get();
    if (config.settings.windowMode == WindowMode::Windowed)
    {
        glfwSetWindowSize(gw, config.settings.width, config.settings.height);
        return;
    }

    if (config.settings.windowMode == WindowMode::Fullscreen)
    {
        GLFWmonitor* monitor = glfwGetWindowMonitor(gw);
        if (monitor == nullptr)
            monitor = glfwGetPrimaryMonitor();
        if (monitor == nullptr)
            return;

        const GLFWvidmode* mode        = glfwGetVideoMode(monitor);
        const int          refreshRate = mode != nullptr ? mode->refreshRate : GLFW_DONT_CARE;
        glfwSetWindowMonitor(gw, monitor, 0, 0, config.settings.width, config.settings.height, refreshRate);
    }
}

bool GLFWOutputWindow::shouldClose() const
{
    return glfwWindowShouldClose(window.get());
}

glm::dvec2 GLFWOutputWindow::pollEvents(bool relativeMouse)
{
    auto* const native  = window.get();
    const bool  capture = relativeMouse && glfwGetWindowAttrib(native, GLFW_FOCUSED);
    const int   mode    = capture ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL;
    if (glfwGetInputMode(native, GLFW_CURSOR) != mode)
        glfwSetInputMode(native, GLFW_CURSOR, mode);

    // In disabled mode GLFW supplies unbounded virtual coordinates and restores
    // the original pointer on release. Sample after switching to avoid a warp delta.
    glm::dvec2 start{};
    if (capture)
        glfwGetCursorPos(native, &start.x, &start.y);
    glfwPollEvents();
    if (!capture)
        return {};
    if (!glfwGetWindowAttrib(native, GLFW_FOCUSED))
    {
        glfwSetInputMode(native, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        return {};
    }

    glm::dvec2 end{};
    glfwGetCursorPos(native, &end.x, &end.y);
    return end - start;
}

void GLFWOutputWindow::getSize(int& width, int& height) const
{
    glfwGetFramebufferSize(window.get(), &width, &height);
}

void* GLFWOutputWindow::getWindow() const
{
    return window.get();
}

WindowSettings GLFWOutputWindow::getRuntimeSettings() const
{
    WindowSettings settings = config.settings;
    glfwGetWindowSize(window.get(), &settings.width, &settings.height);
    return settings;
}

void GLFWOutputWindow::framebufferResizeCallbackStatic(GLFWwindow* window, int width, int height)
{
    auto* const app = static_cast<GLFWOutputWindow*>(glfwGetWindowUserPointer(window));
    if (!app)
        return;

    app->eventBus.emit(GtsWindowResizeEvent{width, height});

    // A display scale change can move a stationary cursor in framebuffer pixels.
    double x, y;
    glfwGetCursorPos(window, &x, &y);
    app->publishCursorPosition(x, y);
}

void GLFWOutputWindow::onKeyPressedCallbackStatic(GLFWwindow* window, int key, int scancode, int action, int mods)
{
    auto* const app = static_cast<GLFWOutputWindow*>(glfwGetWindowUserPointer(window));
    if (!app)
        return;

    const GtsKey gtsKey  = app->keyTranslator->fromPlatformScancode(scancode);
    const bool   pressed = !app->keyTranslator->isReleaseAction(action);
    app->eventBus.emit(GtsKeyEvent{gtsKey, pressed, mods});
}

void GLFWOutputWindow::onMouseButtonCallbackStatic(GLFWwindow* window, int button, int action, int mods)
{
    auto* const app = static_cast<GLFWOutputWindow*>(glfwGetWindowUserPointer(window));
    if (!app)
        return;

    app->eventBus.emit(GtsMouseButtonEvent{button, action != GLFW_RELEASE, mods});
}

void GLFWOutputWindow::onCursorPositionCallbackStatic(GLFWwindow* window, double xpos, double ypos)
{
    auto* const app = static_cast<GLFWOutputWindow*>(glfwGetWindowUserPointer(window));
    if (app)
        app->publishCursorPosition(xpos, ypos);
}

void GLFWOutputWindow::publishCursorPosition(double x, double y)
{
    auto* const native = window.get();
    if (glfwGetInputMode(native, GLFW_CURSOR) == GLFW_CURSOR_DISABLED)
        return;

    int windowWidth, windowHeight, framebufferWidth, framebufferHeight;
    glfwGetWindowSize(native, &windowWidth, &windowHeight);
    glfwGetFramebufferSize(native, &framebufferWidth, &framebufferHeight);
    if (windowWidth <= 0 || windowHeight <= 0 || framebufferWidth <= 0 || framebufferHeight <= 0)
        return;

    eventBus.emit(GtsCursorPositionEvent{x * framebufferWidth / windowWidth, y * framebufferHeight / windowHeight});
}

void GLFWOutputWindow::onScrollCallbackStatic(GLFWwindow* window, double xoffset, double yoffset)
{
    auto* const app = static_cast<GLFWOutputWindow*>(glfwGetWindowUserPointer(window));
    if (!app)
        return;

    app->eventBus.emit(GtsScrollEvent{xoffset, yoffset});
}
