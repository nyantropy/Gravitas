#pragma once

#include <vector>
#include <vulkan/vulkan.h>

class FormatUtil
{
    public:
    static VkFormat findSupportedFormat(VkPhysicalDevice             physicalDevice,
                                        const std::vector<VkFormat>& candidates,
                                        VkImageTiling                tiling,
                                        VkFormatFeatureFlags         features);
};