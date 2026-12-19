#include "VulkanSwapChain.h"

#include <stdexcept>

#include <algorithm>
#include <limits>
#include <utility>

#include "ImageUtil.h"
#include "VulkanResult.h"

VulkanSwapChain::VulkanSwapChain(VulkanSwapChainConfig config) : config(std::move(config))
{
    const SwapChainSupportDetails& support = this->config.swapChainSupportDetails;
    if (support.formats.empty())
        throw std::runtime_error("no Vulkan surface formats available");
    const auto               preferred = std::find_if(support.formats.begin(),
                                                      support.formats.end(),
                                                      [](const VkSurfaceFormatKHR& format)
                                                      {
                                            return format.format == VK_FORMAT_B8G8R8A8_SRGB &&
                                                   format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
                                                      });
    const VkSurfaceFormatKHR format    = preferred == support.formats.end() ? support.formats.front() : *preferred;
    const auto               hasMode   = [&](VkPresentModeKHR wanted)
    {
        return std::find(support.presentModes.begin(), support.presentModes.end(), wanted) !=
               support.presentModes.end();
    };
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    switch (this->config.presentModePreference)
    {
    case PresentModePreference::Immediate:
        if (hasMode(VK_PRESENT_MODE_IMMEDIATE_KHR))
            mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
        else if (hasMode(VK_PRESENT_MODE_MAILBOX_KHR))
            mode = VK_PRESENT_MODE_MAILBOX_KHR;
        break;
    case PresentModePreference::Mailbox:
        if (hasMode(VK_PRESENT_MODE_MAILBOX_KHR))
            mode = VK_PRESENT_MODE_MAILBOX_KHR;
        else if (hasMode(VK_PRESENT_MODE_IMMEDIATE_KHR))
            mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
        break;
    case PresentModePreference::Fifo:
        break;
    }
    VkExtent2D extent = support.capabilities.currentExtent;
    if (extent.width == std::numeric_limits<uint32_t>::max())
    {
        if (this->config.outputWindowPtr == nullptr)
            throw std::invalid_argument("swapchain extent requires an output window");
        int width  = 0;
        int height = 0;
        this->config.outputWindowPtr->getSize(width, height);
        extent.width  = std::clamp(static_cast<uint32_t>(width),
                                   support.capabilities.minImageExtent.width,
                                   support.capabilities.maxImageExtent.width);
        extent.height = std::clamp(static_cast<uint32_t>(height),
                                   support.capabilities.minImageExtent.height,
                                   support.capabilities.maxImageExtent.height);
    }
    uint32_t count = support.capabilities.minImageCount + 1;
    if (support.capabilities.maxImageCount > 0 && count > support.capabilities.maxImageCount)
        count = support.capabilities.maxImageCount;

    const QueueFamilyIndices& indices = this->config.queueFamilyIndices;
    const uint32_t            families[]{indices.graphicsFamily.value(), indices.presentFamily.value()};
    VkSwapchainCreateInfoKHR  create{};
    create.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    create.surface          = this->config.vkSurface;
    create.minImageCount    = count;
    create.imageFormat      = format.format;
    create.imageColorSpace  = format.colorSpace;
    create.imageExtent      = extent;
    create.imageArrayLayers = 1;
    create.imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (indices.graphicsFamily != indices.presentFamily)
    {
        create.imageSharingMode      = VK_SHARING_MODE_CONCURRENT;
        create.queueFamilyIndexCount = 2;
        create.pQueueFamilyIndices   = families;
    }
    else
        create.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    create.preTransform   = support.capabilities.currentTransform;
    create.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    create.presentMode    = mode;
    create.clipped        = VK_TRUE;
    requireVulkanSuccess(vkCreateSwapchainKHR(this->config.vkDevice, &create, nullptr, &swapChain),
                         "failed to create swap chain");
    try
    {
        requireVulkanSuccess(vkGetSwapchainImagesKHR(this->config.vkDevice, swapChain, &count, nullptr),
                             "failed to count swapchain images");
        swapChainImages.resize(count);
        requireVulkanSuccess(vkGetSwapchainImagesKHR(this->config.vkDevice, swapChain, &count, swapChainImages.data()),
                             "failed to read swapchain images");
        swapChainImages.resize(count);
        swapChainImageFormat = format.format;
        swapChainExtent      = extent;
        selectedPresentMode  = mode;
        swapChainImageViews.reserve(count);
        for (VkImage image : swapChainImages)
            swapChainImageViews.push_back(
                ImageUtil::createImageView(this->config.vkDevice, image, format.format, VK_IMAGE_ASPECT_COLOR_BIT));
    }
    catch (...)
    {
        for (VkImageView view : swapChainImageViews)
            vkDestroyImageView(this->config.vkDevice, view, nullptr);
        vkDestroySwapchainKHR(this->config.vkDevice, swapChain, nullptr);
        throw;
    }
}

VulkanSwapChain::~VulkanSwapChain()
{
    for (VkImageView view : swapChainImageViews)
        vkDestroyImageView(config.vkDevice, view, nullptr);
    vkDestroySwapchainKHR(config.vkDevice, swapChain, nullptr);
}

VkSwapchainKHR VulkanSwapChain::getSwapChain() const
{
    return swapChain;
}
const std::vector<VkImage>& VulkanSwapChain::getSwapChainImages() const
{
    return swapChainImages;
}
VkFormat VulkanSwapChain::getSwapChainImageFormat() const
{
    return swapChainImageFormat;
}
VkExtent2D VulkanSwapChain::getSwapChainExtent() const
{
    return swapChainExtent;
}
const std::vector<VkImageView>& VulkanSwapChain::getSwapChainImageViews() const
{
    return swapChainImageViews;
}
VkPresentModeKHR VulkanSwapChain::getPresentMode() const
{
    return selectedPresentMode;
}
