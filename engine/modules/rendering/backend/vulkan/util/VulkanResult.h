#pragma once

#include <vulkan/vulkan.h>

void requireVulkanSuccess(VkResult result, const char* operation);
