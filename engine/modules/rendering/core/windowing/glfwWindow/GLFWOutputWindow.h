#pragma once

#include <memory>

struct GLFWwindow;
class GLFWKeyTranslator;

#include "OutputWindow.h"
#include "OutputWindowConfig.h"

class GLFWOutputWindow : public OutputWindow
{
    public:
    GLFWOutputWindow(OutputWindowConfig config, GtsPlatformEventBus& eventBus);
    ~GLFWOutputWindow() override;

    bool           shouldClose() const override;
    glm::dvec2     pollEvents(bool relativeMouse) override;
    void           getSize(int& width, int& height) const override;
    WindowSettings getRuntimeSettings() const override;
    void*          getWindow() const override;

    std::string readText() const override;
    bool        writeText(const std::string& text) override;

    void setWindowed() override;
    void setBorderlessFullscreen() override;
    void setFullscreen() override;
    void setWindowMode(WindowMode mode) override;
    void setWindowSize(int width, int height) override;
    void applyWindowSettings(
        int width, int height, WindowMode mode, int monitorIndex, const std::string& monitorName = {}) override;
    std::vector<GraphicsMonitorInfo> getAvailableMonitors() const override;

    private:
    struct WindowDeleter
    {
        void operator()(GLFWwindow* nativeWindow) const noexcept;
    };

    std::unique_ptr<GLFWwindow, WindowDeleter> window;
    std::unique_ptr<GLFWKeyTranslator>         keyTranslator;

    // saved windowed state for restoring after fullscreen
    int savedX = 0, savedY = 0;

    // this basically just takes the glfw specific event and directs it to whatever callback we have assigned via
    // setOnWindowResizeCallback()
    // could expand this to account for more than one callback, but i dont think it needs to be done for now
    static void framebufferResizeCallbackStatic(GLFWwindow* window, int width, int height);

    static void onKeyPressedCallbackStatic(GLFWwindow* window, int key, int scancode, int action, int mods);

    static void onMouseButtonCallbackStatic(GLFWwindow* window, int button, int action, int mods);

    static void onCursorPositionCallbackStatic(GLFWwindow* window, double xpos, double ypos);

    void publishCursorPosition(double x, double y);

    static void onScrollCallbackStatic(GLFWwindow* window, double xoffset, double yoffset);
};
