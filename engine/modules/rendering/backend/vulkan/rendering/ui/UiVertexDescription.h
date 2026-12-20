#pragma once

#include <array>
#include <vulkan/vulkan.h>

// Vulkan vertex input descriptions for the UI vertex format.
//   layout(location = 0) in vec2 inPos;   — offset  0, 8 bytes
//   layout(location = 1) in vec2 inUV;    — offset  8, 8 bytes
//   layout(location = 2) in vec4 inColor; — offset 16, 16 bytes
// Stride: 32 bytes  (matches sizeof(UiVertex)).
struct UiVertexDescription
{
    static VkVertexInputBindingDescription                  getBindingDescription();
    static std::array<VkVertexInputAttributeDescription, 3> getAttributeDescriptions();
};
