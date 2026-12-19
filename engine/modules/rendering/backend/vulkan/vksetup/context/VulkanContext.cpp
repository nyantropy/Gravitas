#include "VulkanContext.h"

#include "OutputWindow.h"

#include <cassert>
#include <memory>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>

// config of this class
#include "VulkanContextConfig.h"

// vulkan instance includes
#include "VulkanInstanceConfig.h"
#include "VulkanInstance.h"

// window surface includes
#include "GLFWVulkanSurface.h"

// physical device includes
#include "VulkanPhysicalDevice.h"
#include "VulkanPhysicalDeviceConfig.h"

// logical device includes
#include "VulkanLogicalDevice.h"
#include "VulkanLogicalDeviceConfig.h"

// swapchain includes
#include "VulkanSwapChain.h"
#include "VulkanSwapChainConfig.h"

#include <utility>
#include <stdexcept>

void VulkanContext::createSwapChain()
{
    VulkanSwapChainConfig vscConfig;
    vscConfig.vkSurface               = this->getSurface();
    vscConfig.vkDevice                = this->getDevice();
    vscConfig.swapChainSupportDetails = physicalDeviceOwner->refreshSwapChainSupportDetails();
    vscConfig.queueFamilyIndices      = this->getQueueFamilyIndices();
    vscConfig.outputWindowPtr         = this->config.outputWindowPtr;
    vscConfig.presentModePreference   = this->config.presentModePreference;
    swapChainOwner                    = std::make_unique<VulkanSwapChain>(vscConfig);
}

VulkanContext::VulkanContext(VulkanContextConfig inConfig) : config(std::move(inConfig))
{
    if (config.enableSurfaceSupport && config.outputWindowPtr == nullptr)
        throw std::invalid_argument("Vulkan surface support requires an output window");

    // configure extensions
    // need to rework this for the case of no window being present
    // Headless startup requests no window-surface extensions.
    if (config.enableValidationLayers)
        config.vulkanInstanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

    // make a new vulkan instance with the config
    VulkanInstanceConfig instanceConfig;
    instanceConfig.enableValidationLayers = config.enableValidationLayers;
    instanceConfig.extensions             = config.vulkanInstanceExtensions;
    instanceConfig.applicationName        = config.applicationName;
    instanceOwner                         = std::make_unique<VulkanInstance>(instanceConfig);
    if (config.enableSurfaceSupport)
    {
        VulkanSurfaceConfig surfaceConfig;
        surfaceConfig.vkInstance   = getInstance();
        surfaceConfig.nativeWindow = config.outputWindowPtr->getWindow();
        surfaceOwner               = std::make_unique<GLFWVulkanSurface>(surfaceConfig);
    }

    VulkanPhysicalDeviceConfig physicalConfig;
    physicalConfig.vkInstance            = getInstance();
    physicalConfig.vkSurface             = config.enableSurfaceSupport ? getSurface() : VK_NULL_HANDLE;
    physicalConfig.requirePresentSupport = config.enableSurfaceSupport;
    physicalDeviceOwner                  = std::make_unique<VulkanPhysicalDevice>(physicalConfig);

    VulkanLogicalDeviceConfig deviceConfig;
    // first of all we need the instance, as for pretty much anything in the build order here
    // Device creation itself uses the selected physical device.
    // we need the physical device, as well as its extensions and the queue family indices
    deviceConfig.vkPhysicalDevice         = getPhysicalDevice();
    deviceConfig.physicalDeviceExtensions = getPhysicalDeviceExtensions();
    deviceConfig.queueFamilyIndices       = getQueueFamilyIndices();
    deviceConfig.requirePresentQueue      = config.enableSurfaceSupport;
    // vk logical device also has validation layers
    // Validation is configured on the instance; no device layers are enabled.
    logicalDeviceOwner = std::make_unique<VulkanLogicalDevice>(deviceConfig);

    if (config.enableSurfaceSupport)
        createSwapChain();
    if (swapChainOwner)
        registerFrameOutput(swapChainOwner->getSwapChainImageViews(),
                            swapChainOwner->getSwapChainImageFormat(),
                            swapChainOwner->getSwapChainExtent(),
                            swapChainOwner->getPresentMode());
    else
        frameOutputExtent = {config.renderWidth, config.renderHeight};
}

// manual destructor to maintain correct order of destruction
VulkanContext::~VulkanContext()
{
    if (swapChainOwner)
        swapChainOwner.reset();
    if (logicalDeviceOwner)
        logicalDeviceOwner.reset();
    if (physicalDeviceOwner)
        physicalDeviceOwner.reset();
    if (surfaceOwner)
        surfaceOwner.reset();
    if (instanceOwner)
        instanceOwner.reset();
}

// expose vulkan objects by simply accessing the getters from wrapper classes
// ---------------------------------------------------------------------------------
// related to VulkanInstance
VkInstance VulkanContext::getInstance() const
{
    return instanceOwner->getInstance();
}

// related to VulkanSurface
VkSurfaceKHR VulkanContext::getSurface() const
{
    return surfaceOwner->getSurface();
}

// related to VulkanPhysicalDevice
VkPhysicalDevice VulkanContext::getPhysicalDevice() const
{
    return physicalDeviceOwner->getPhysicalDevice();
}

const QueueFamilyIndices& VulkanContext::getQueueFamilyIndices() const
{
    return physicalDeviceOwner->getQueueFamilyIndices();
}

const std::vector<const char*>& VulkanContext::getPhysicalDeviceExtensions() const
{
    return physicalDeviceOwner->getPhysicalDeviceExtensions();
}

// related to VulkanLogicalDevice
VkDevice VulkanContext::getDevice() const
{
    return logicalDeviceOwner->getDevice();
}

VkQueue VulkanContext::getGraphicsQueue() const
{
    return logicalDeviceOwner->getGraphicsQueue();
}

VkQueue VulkanContext::getPresentQueue() const
{
    return logicalDeviceOwner->getPresentQueue();
}

VkCommandPool VulkanContext::getCommandPool() const
{
    return logicalDeviceOwner->getCommandPool();
}

// related to VulkanSwapChain
VkSwapchainKHR VulkanContext::getSwapChain() const
{
    return swapChainOwner->getSwapChain();
}

const std::vector<VkImage>& VulkanContext::getSwapChainImages() const
{
    return swapChainOwner->getSwapChainImages();
}

VkFormat VulkanContext::getSwapChainImageFormat() const
{
    return swapChainOwner->getSwapChainImageFormat();
}

VkExtent2D VulkanContext::getSwapChainExtent() const
{
    return swapChainOwner->getSwapChainExtent();
}

const std::vector<VkImageView>& VulkanContext::getSwapChainImageViews() const
{
    return swapChainOwner->getSwapChainImageViews();
}

VkPresentModeKHR VulkanContext::getPresentMode() const
{
    return swapChainOwner->getPresentMode();
}

void VulkanContext::recreateSwapChain(PresentModePreference presentModePreference)
{
    if (!config.enableSurfaceSupport)
        return;

    config.presentModePreference = presentModePreference;
    frameOutputImageViews        = nullptr;
    if (swapChainOwner)
        swapChainOwner.reset();

    createSwapChain();
    registerFrameOutput(swapChainOwner->getSwapChainImageViews(),
                        swapChainOwner->getSwapChainImageFormat(),
                        swapChainOwner->getSwapChainExtent(),
                        swapChainOwner->getPresentMode());
}

void VulkanContext::registerFrameOutput(const std::vector<VkImageView>& imageViews,
                                        VkFormat                        format,
                                        VkExtent2D                      extent,
                                        VkPresentModeKHR                presentMode)
{
    frameOutputImageViews  = &imageViews;
    frameOutputFormat      = format;
    frameOutputExtent      = extent;
    frameOutputPresentMode = presentMode;
}

const std::vector<VkImageView>& VulkanContext::getFrameOutputImageViews() const
{
    assert(frameOutputImageViews != nullptr &&
           "registerFrameOutput() must be called before accessing frame output image views");
    return *frameOutputImageViews;
}

VkFormat VulkanContext::getFrameOutputFormat() const
{
    return frameOutputFormat;
}

VkExtent2D VulkanContext::getFrameOutputExtent() const
{
    return frameOutputExtent;
}

VkPresentModeKHR VulkanContext::getFrameOutputPresentMode() const
{
    return frameOutputPresentMode;
}
