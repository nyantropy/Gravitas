#include "VulkanResult.h"

#include <stdexcept>
#include <string>

void requireVulkanSuccess(VkResult result, const char* operation)
{
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + " (VkResult " + std::to_string(result) + ")");
}
