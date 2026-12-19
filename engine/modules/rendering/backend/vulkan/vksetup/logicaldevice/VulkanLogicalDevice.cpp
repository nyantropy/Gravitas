#include "VulkanLogicalDevice.h"

#include <vector>

#include <iostream>
#include <set>
#include <utility>

#include "VulkanResult.h"

VulkanLogicalDevice::VulkanLogicalDevice(VulkanLogicalDeviceConfig config) : config(std::move(config))
{
    const QueueFamilyIndices& indices = this->config.queueFamilyIndices;
    std::set<uint32_t>        families{indices.graphicsFamily.value()};
    if (this->config.requirePresentQueue && indices.presentFamily.has_value())
        families.insert(indices.presentFamily.value());

    const float                          priority = 1.0f;
    std::vector<VkDeviceQueueCreateInfo> queues;
    for (uint32_t family : families)
    {
        VkDeviceQueueCreateInfo queue{};
        queue.sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queue.queueFamilyIndex = family;
        queue.queueCount       = 1;
        queue.pQueuePriorities = &priority;
        queues.push_back(queue);
    }
    VkPhysicalDeviceFeatures features{};
    features.samplerAnisotropy = VK_TRUE;
    VkDeviceCreateInfo create{};
    create.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    create.queueCreateInfoCount    = static_cast<uint32_t>(queues.size());
    create.pQueueCreateInfos       = queues.data();
    create.pEnabledFeatures        = &features;
    create.enabledExtensionCount   = static_cast<uint32_t>(this->config.physicalDeviceExtensions.size());
    create.ppEnabledExtensionNames = this->config.physicalDeviceExtensions.data();
    requireVulkanSuccess(vkCreateDevice(this->config.vkPhysicalDevice, &create, nullptr, &device),
                         "failed to create logical device");
    vkGetDeviceQueue(device, indices.graphicsFamily.value(), 0, &graphicsQueue);
    presentQueue = graphicsQueue;
    if (this->config.requirePresentQueue && indices.presentFamily.has_value())
        vkGetDeviceQueue(device, indices.presentFamily.value(), 0, &presentQueue);

    VkCommandPoolCreateInfo pool{};
    pool.sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool.flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    pool.queueFamilyIndex = indices.graphicsFamily.value();
    const VkResult result = vkCreateCommandPool(device, &pool, nullptr, &commandPool);
    if (result != VK_SUCCESS)
    {
        vkDestroyDevice(device, nullptr);
        requireVulkanSuccess(result, "failed to create graphics command pool");
    }
}

// increased robustness of destructor here
VulkanLogicalDevice::~VulkanLogicalDevice()
{
    if (device == VK_NULL_HANDLE)
        return;
    const VkResult result = vkDeviceWaitIdle(device);
    if (result != VK_SUCCESS)
        std::cerr << "[vulkan] device wait failed during teardown (VkResult " << result << ")\n";
    vkDestroyCommandPool(device, commandPool, nullptr);
    vkDestroyDevice(device, nullptr);
}

VkDevice VulkanLogicalDevice::getDevice() const
{
    return device;
}
VkQueue VulkanLogicalDevice::getGraphicsQueue() const
{
    return graphicsQueue;
}
VkQueue VulkanLogicalDevice::getPresentQueue() const
{
    return presentQueue;
}
VkCommandPool VulkanLogicalDevice::getCommandPool() const
{
    return commandPool;
}
