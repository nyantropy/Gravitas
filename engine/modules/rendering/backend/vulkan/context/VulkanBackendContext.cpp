#include "VulkanBackendContext.h"

#include "VulkanContext.h"

VulkanBackendContext::VulkanBackendContext(VulkanContext& context) : context(context) {}

VulkanContext& VulkanBackendContext::vulkanContext() const
{
    return context;
}

VkPhysicalDevice VulkanBackendContext::physicalDevice() const
{
    return context.getPhysicalDevice();
}

const QueueFamilyIndices& VulkanBackendContext::queueFamilyIndices() const
{
    return context.getQueueFamilyIndices();
}

VkDevice VulkanBackendContext::device() const
{
    return context.getDevice();
}

VkQueue VulkanBackendContext::graphicsQueue() const
{
    return context.getGraphicsQueue();
}

VkQueue VulkanBackendContext::presentQueue() const
{
    return context.getPresentQueue();
}

VkCommandPool VulkanBackendContext::commandPool() const
{
    return context.getCommandPool();
}

VkSwapchainKHR VulkanBackendContext::swapChain() const
{
    return context.getSwapChain();
}

const std::vector<VkImage>& VulkanBackendContext::swapChainImages() const
{
    return context.getSwapChainImages();
}

VkFormat VulkanBackendContext::swapChainImageFormat() const
{
    return context.getSwapChainImageFormat();
}

VkExtent2D VulkanBackendContext::swapChainExtent() const
{
    return context.getSwapChainExtent();
}

const std::vector<VkImageView>& VulkanBackendContext::swapChainImageViews() const
{
    return context.getSwapChainImageViews();
}

VkPresentModeKHR VulkanBackendContext::presentMode() const
{
    return context.getPresentMode();
}

const std::vector<VkImageView>& VulkanBackendContext::frameOutputImageViews() const
{
    return context.getFrameOutputImageViews();
}

VkFormat VulkanBackendContext::frameOutputFormat() const
{
    return context.getFrameOutputFormat();
}

VkExtent2D VulkanBackendContext::frameOutputExtent() const
{
    return context.getFrameOutputExtent();
}
