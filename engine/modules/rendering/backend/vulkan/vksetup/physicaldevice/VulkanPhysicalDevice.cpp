#include "VulkanPhysicalDevice.h"

#include <stdexcept>

#include <algorithm>
#include <cstring>
#include <utility>

#include "VulkanResult.h"

VulkanPhysicalDevice::VulkanPhysicalDevice(VulkanPhysicalDeviceConfig config) : config(std::move(config))
{
    if (this->config.requirePresentSupport)
        physicalDeviceExtensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};

    uint32_t deviceCount = 0;
    requireVulkanSuccess(vkEnumeratePhysicalDevices(this->config.vkInstance, &deviceCount, nullptr),
                         "failed to enumerate Vulkan GPUs");
    if (deviceCount == 0)
        throw std::runtime_error("failed to find GPUs with Vulkan support!");
    std::vector<VkPhysicalDevice> devices(deviceCount);
    requireVulkanSuccess(vkEnumeratePhysicalDevices(this->config.vkInstance, &deviceCount, devices.data()),
                         "failed to read Vulkan GPUs");
    devices.resize(deviceCount);
    for (VkPhysicalDevice candidate : devices)
    {
        QueueFamilyIndices indices;
        uint32_t           familyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, nullptr);
        std::vector<VkQueueFamilyProperties> families(familyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &familyCount, families.data());
        families.resize(familyCount);
        for (uint32_t i = 0; i < familyCount; ++i)
        {
            if (families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
            {
                indices.graphicsFamily          = i;
                indices.graphicsSupportsCompute = (families[i].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0;
            }
            if (this->config.requirePresentSupport)
            {
                VkBool32 supported = VK_FALSE;
                requireVulkanSuccess(
                    vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, this->config.vkSurface, &supported),
                    "failed to query presentation queue support");
                if (supported)
                    indices.presentFamily = i;
            }
            if (indices.isComplete(this->config.requirePresentSupport))
                break;
        }

        bool extensionsSupported = true;
        bool swapChainAdequate   = true;
        if (this->config.requirePresentSupport)
        {
            uint32_t extensionCount = 0;
            requireVulkanSuccess(vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, nullptr),
                                 "failed to enumerate device extensions");
            std::vector<VkExtensionProperties> extensions(extensionCount);
            requireVulkanSuccess(
                vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, extensions.data()),
                "failed to read device extensions");
            extensions.resize(extensionCount);
            extensionsSupported =
                std::all_of(physicalDeviceExtensions.begin(),
                            physicalDeviceExtensions.end(),
                            [&](const char* required)
                            {
                                return std::any_of(extensions.begin(),
                                                   extensions.end(),
                                                   [&](const VkExtensionProperties& available)
                                                   {
                                                       return std::strcmp(required, available.extensionName) == 0;
                                                   });
                            });
            if (extensionsSupported)
            {
                swapChainSupportDetails = querySwapChainSupport(candidate);
                swapChainAdequate =
                    !swapChainSupportDetails.formats.empty() && !swapChainSupportDetails.presentModes.empty();
            }
        }
        VkPhysicalDeviceFeatures supported{};
        vkGetPhysicalDeviceFeatures(candidate, &supported);
        if (indices.isComplete(this->config.requirePresentSupport) && extensionsSupported && swapChainAdequate &&
            supported.samplerAnisotropy)
        {
            physicalDevice     = candidate;
            queueFamilyIndices = indices;
            break;
        }
    }
    if (physicalDevice == VK_NULL_HANDLE)
        throw std::runtime_error("failed to find a suitable GPU!");
}

VulkanPhysicalDevice::~VulkanPhysicalDevice() = default;

VkPhysicalDevice VulkanPhysicalDevice::getPhysicalDevice() const
{
    return physicalDevice;
}
const QueueFamilyIndices& VulkanPhysicalDevice::getQueueFamilyIndices() const
{
    return queueFamilyIndices;
}

const std::vector<const char*>& VulkanPhysicalDevice::getPhysicalDeviceExtensions() const
{
    return physicalDeviceExtensions;
}

const SwapChainSupportDetails& VulkanPhysicalDevice::refreshSwapChainSupportDetails()
{
    if (config.requirePresentSupport && physicalDevice != VK_NULL_HANDLE)
        swapChainSupportDetails = querySwapChainSupport(physicalDevice);
    return swapChainSupportDetails;
}

SwapChainSupportDetails VulkanPhysicalDevice::querySwapChainSupport(VkPhysicalDevice device)
{
    SwapChainSupportDetails details;
    requireVulkanSuccess(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, config.vkSurface, &details.capabilities),
                         "failed to query surface capabilities");
    uint32_t count = 0;
    requireVulkanSuccess(vkGetPhysicalDeviceSurfaceFormatsKHR(device, config.vkSurface, &count, nullptr),
                         "failed to enumerate surface formats");
    if (count != 0)
    {
        details.formats.resize(count);
        requireVulkanSuccess(
            vkGetPhysicalDeviceSurfaceFormatsKHR(device, config.vkSurface, &count, details.formats.data()),
            "failed to read surface formats");
        details.formats.resize(count);
    }
    count = 0;
    requireVulkanSuccess(vkGetPhysicalDeviceSurfacePresentModesKHR(device, config.vkSurface, &count, nullptr),
                         "failed to enumerate presentation modes");
    if (count != 0)
    {
        details.presentModes.resize(count);
        requireVulkanSuccess(
            vkGetPhysicalDeviceSurfacePresentModesKHR(device, config.vkSurface, &count, details.presentModes.data()),
            "failed to read presentation modes");
        details.presentModes.resize(count);
    }
    return details;
}
