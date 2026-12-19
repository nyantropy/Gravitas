#pragma once

#include <vector>
#include <vulkan/vulkan.h>

class VulkanContext;
struct QueueFamilyIndices;

class VulkanBackendContext
{
    public:
    explicit VulkanBackendContext(VulkanContext& context);

    VulkanContext& vulkanContext() const;

    VkPhysicalDevice          physicalDevice() const;
    const QueueFamilyIndices& queueFamilyIndices() const;

    VkDevice      device() const;
    VkQueue       graphicsQueue() const;
    VkQueue       presentQueue() const;
    VkCommandPool commandPool() const;

    VkSwapchainKHR                  swapChain() const;
    const std::vector<VkImage>&     swapChainImages() const;
    VkFormat                        swapChainImageFormat() const;
    VkExtent2D                      swapChainExtent() const;
    const std::vector<VkImageView>& swapChainImageViews() const;
    VkPresentModeKHR                presentMode() const;

    const std::vector<VkImageView>& frameOutputImageViews() const;
    VkFormat                        frameOutputFormat() const;
    VkExtent2D                      frameOutputExtent() const;

    private:
    // Required borrow; the context outlives every backend consumer.
    VulkanContext& context;
};
