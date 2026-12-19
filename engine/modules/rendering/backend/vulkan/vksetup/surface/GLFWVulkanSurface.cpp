#include "GLFWVulkanSurface.h"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "VulkanResult.h"

GLFWVulkanSurface::GLFWVulkanSurface(VulkanSurfaceConfig config) : config(config)
{

    requireVulkanSuccess(
        glfwCreateWindowSurface(config.vkInstance, static_cast<GLFWwindow*>(config.nativeWindow), nullptr, &surface),
        "failed to create window surface");

    // this->window = static_cast<GLFWwindow*>(vwindow->getWindow());
}

GLFWVulkanSurface::~GLFWVulkanSurface()
{
    vkDestroySurfaceKHR(this->config.vkInstance, surface, nullptr);
}

VkSurfaceKHR GLFWVulkanSurface::getSurface() const
{
    return surface;
}
