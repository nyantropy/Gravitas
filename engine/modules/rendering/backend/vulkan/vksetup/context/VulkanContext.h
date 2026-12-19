#pragma once

#include <memory>
#include <vector>
#include <vulkan/vulkan.h>
#include "VulkanContextConfig.h"

class VulkanInstance;
class GLFWVulkanSurface;
class VulkanPhysicalDevice;
class VulkanLogicalDevice;
class VulkanSwapChain;
struct QueueFamilyIndices;

// make a class that acts as a vulkan context, as a glue to hold it all together
class VulkanContext
{
    private:
    VulkanContextConfig config;

    // using unique pointers here seems like a good idea, the context "owns" all of the puzzle pieces
    std::unique_ptr<VulkanInstance>       instanceOwner;
    std::unique_ptr<GLFWVulkanSurface>    surfaceOwner;
    std::unique_ptr<VulkanPhysicalDevice> physicalDeviceOwner;
    std::unique_ptr<VulkanLogicalDevice>  logicalDeviceOwner;
    std::unique_ptr<VulkanSwapChain>      swapChainOwner;
    // Borrowed from the current frame-output owner; re-register replacement views.
    const std::vector<VkImageView>* frameOutputImageViews = nullptr;
    VkFormat                        frameOutputFormat     = VK_FORMAT_UNDEFINED;
    VkExtent2D                      frameOutputExtent{1, 1};
    VkPresentModeKHR                frameOutputPresentMode = VK_PRESENT_MODE_IMMEDIATE_KHR;

    void createSwapChain();

    public:
    VulkanContext(VulkanContextConfig config);

    // manual destructor to maintain correct order of destruction
    ~VulkanContext();

    // expose vulkan objects by simply accessing the getters from wrapper classes
    // ---------------------------------------------------------------------------------
    // related to VulkanInstance
    VkInstance getInstance() const;

    // related to VulkanSurface
    VkSurfaceKHR getSurface() const;

    // related to VulkanPhysicalDevice
    VkPhysicalDevice                getPhysicalDevice() const;
    const QueueFamilyIndices&       getQueueFamilyIndices() const;
    const std::vector<const char*>& getPhysicalDeviceExtensions() const;

    // related to VulkanLogicalDevice
    VkDevice      getDevice() const;
    VkQueue       getGraphicsQueue() const;
    VkQueue       getPresentQueue() const;
    VkCommandPool getCommandPool() const;

    // related to VulkanSwapChain
    VkSwapchainKHR                  getSwapChain() const;
    const std::vector<VkImage>&     getSwapChainImages() const;
    VkFormat                        getSwapChainImageFormat() const;
    VkExtent2D                      getSwapChainExtent() const;
    const std::vector<VkImageView>& getSwapChainImageViews() const;
    VkPresentModeKHR                getPresentMode() const;

    void recreateSwapChain(PresentModePreference presentModePreference);

    void registerFrameOutput(const std::vector<VkImageView>& imageViews,
                             VkFormat                        format,
                             VkExtent2D                      extent,
                             VkPresentModeKHR                presentMode);

    const std::vector<VkImageView>& getFrameOutputImageViews() const;
    VkFormat                        getFrameOutputFormat() const;
    VkExtent2D                      getFrameOutputExtent() const;
    VkPresentModeKHR                getFrameOutputPresentMode() const;
};
