#pragma once

#include <vulkan/vulkan.h>
#include <vector>

#include "VulkanSwapChainConfig.h"
#include "SwapChainSupportDetails.h"
#include "QueueFamilyIndices.h"

class VulkanSwapChain
{
    private:
    VkSwapchainKHR           swapChain;
    std::vector<VkImage>     swapChainImages;
    VkFormat                 swapChainImageFormat;
    VkExtent2D               swapChainExtent;
    std::vector<VkImageView> swapChainImageViews;
    VkPresentModeKHR         selectedPresentMode = VK_PRESENT_MODE_FIFO_KHR;

    VulkanSwapChainConfig config;

    public:
    VulkanSwapChain(VulkanSwapChainConfig config);
    ~VulkanSwapChain();
    VulkanSwapChain(const VulkanSwapChain&)            = delete;
    VulkanSwapChain& operator=(const VulkanSwapChain&) = delete;

    VkSwapchainKHR                  getSwapChain() const;
    const std::vector<VkImage>&     getSwapChainImages() const;
    VkFormat                        getSwapChainImageFormat() const;
    VkExtent2D                      getSwapChainExtent() const;
    const std::vector<VkImageView>& getSwapChainImageViews() const;
    VkPresentModeKHR                getPresentMode() const;
};
