#include "UiVertexDescription.h"
#include "UiCommand.h"
#include <cstddef>
VkVertexInputBindingDescription UiVertexDescription::getBindingDescription()
{
    VkVertexInputBindingDescription desc{};
    desc.binding   = 0;
    desc.stride    = sizeof(UiVertex);
    desc.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    return desc;
}

std::array<VkVertexInputAttributeDescription, 3> UiVertexDescription::getAttributeDescriptions()
{
    std::array<VkVertexInputAttributeDescription, 3> attrs{};

    // inPos: vec2 at offset 0
    attrs[0].binding  = 0;
    attrs[0].location = 0;
    attrs[0].format   = VK_FORMAT_R32G32_SFLOAT;
    attrs[0].offset   = offsetof(UiVertex, pos);

    // inUV: vec2 at offset 8
    attrs[1].binding  = 0;
    attrs[1].location = 1;
    attrs[1].format   = VK_FORMAT_R32G32_SFLOAT;
    attrs[1].offset   = offsetof(UiVertex, uv);

    // inColor: vec4 at offset 16
    attrs[2].binding  = 0;
    attrs[2].location = 2;
    attrs[2].format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    attrs[2].offset   = offsetof(UiVertex, color);

    return attrs;
}
