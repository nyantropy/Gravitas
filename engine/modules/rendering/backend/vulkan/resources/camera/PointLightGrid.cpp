#include "PointLightGrid.h"

#include <array>
#include <cstddef>
#include <cstdint>

#include "GraphicsConstants.h"
#include "LightingFrameData.h"
#include "QueueFamilyIndices.h"
#include "RenderViewport.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"
#include "VulkanShader.h"
#include "VulkanShaderConfig.h"

namespace
{
    // Keep the storage layout and workgroup dimensions in sync with point_lights.glsl and point_light_grid.comp.
    constexpr uint32_t TileSize        = 16;
    constexpr uint32_t DepthSlices     = 32;
    constexpr uint32_t WorkgroupSize   = 64;
    constexpr uint32_t MaxTiles        = 32768; // Covers 3840 x 2160 at full density.
    constexpr uint32_t MaxWordsPerMask = (gts::rendering::MaxPointLights + 31) / 32;

    struct PointLight
    {
        glm::vec4 positionRange;
        glm::vec4 colorIntensity;
        glm::vec4 falloff;
    };

    struct LightUpload
    {
        glm::uvec4                                             viewport;
        glm::uvec4                                             counts;
        std::array<PointLight, gts::rendering::MaxPointLights> lights;
    };

    static_assert(sizeof(PointLight) == 48 && offsetof(LightUpload, lights) == 32);
    static_assert(sizeof(LightUpload) == 32 + 128 * sizeof(PointLight));
} // namespace

VkDeviceSize PointLightGrid::bufferSize()
{
    return sizeof(LightUpload) + (MaxTiles + DepthSlices) * MaxWordsPerMask * sizeof(uint32_t);
}

PointLightGrid::PointLightGrid(const VulkanBackendContext& context, VkDescriptorSetLayout cameraLayout)
    : device(context.device())
{
    if (!context.queueFamilyIndices().graphicsSupportsCompute)
        return;

    const VulkanShader         shader({device, GraphicsConstants::POINT_LIGHT_GRID_PATH});
    VkPipelineLayoutCreateInfo info{};
    info.sType          = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    info.setLayoutCount = 1;
    info.pSetLayouts    = &cameraLayout;
    requireVulkanSuccess(vkCreatePipelineLayout(device, &info, nullptr, &layout),
                         "failed to create point-light grid layout");

    VkComputePipelineCreateInfo compute{};
    compute.sType        = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    compute.stage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    compute.stage.stage  = VK_SHADER_STAGE_COMPUTE_BIT;
    compute.stage.module = shader.getShaderModule();
    compute.stage.pName  = "main";
    compute.layout       = layout;
    const auto result    = vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &compute, nullptr, &pipeline);
    if (result != VK_SUCCESS)
    {
        vkDestroyPipelineLayout(device, layout, nullptr);
        requireVulkanSuccess(result, "failed to create point-light grid pipeline");
    }
}

PointLightGrid::~PointLightGrid()
{
    vkDestroyPipeline(device, pipeline, nullptr);
    vkDestroyPipelineLayout(device, layout, nullptr);
}

void PointLightGrid::record(VkCommandBuffer                                      cmd,
                            VkDescriptorSet                                      cameraSet,
                            VkBuffer                                             buffer,
                            std::span<const gts::rendering::PointLightFrameData> lights,
                            const glm::vec3&                                     cameraPosition,
                            const RenderViewportRect&                            viewport) const
{
    LightUpload upload;
    upload.viewport          = {viewport.x, viewport.y, viewport.width, viewport.height};
    const uint32_t count     = static_cast<uint32_t>(lights.size());
    uint32_t       enclosing = 0;
    for (uint32_t i = 0; i < count; ++i)
    {
        const auto& light = lights[i];
        upload.lights[i]  = {{light.position, light.range}, {light.color, light.intensity}, {light.falloff, 0, 0, 0}};
        const auto offset = light.position - cameraPosition;
        if (glm::dot(offset, offset) <= light.range * light.range)
            ++enclosing;
    }

    // Broad overlapping lights leave most bits set. Use the same ordered list directly in that case.
    const uint32_t columns      = (viewport.width + TileSize - 1) / TileSize;
    const uint32_t rows         = (viewport.height + TileSize - 1) / TileSize;
    const bool     heavyOverlap = enclosing * 4 >= count;
    const bool     clustered    = pipeline && !heavyOverlap && columns * rows <= MaxTiles;
    const uint32_t words        = clustered ? (count + 31) / 32 : 0;
    upload.counts               = {count, words, columns, rows};
    vkCmdUpdateBuffer(cmd, buffer, 0, offsetof(LightUpload, lights) + count * sizeof(PointLight), &upload);

    VkBufferMemoryBarrier barrier{};
    barrier.sType                  = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex    = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex    = VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer                 = buffer;
    barrier.size                   = VK_WHOLE_SIZE;
    barrier.srcAccessMask          = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask          = VK_ACCESS_SHADER_READ_BIT;
    VkPipelineStageFlags consumers = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    if (clustered)
    {
        consumers |= VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
        barrier.dstAccessMask |= VK_ACCESS_SHADER_WRITE_BIT;
    }
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, consumers, 0, 0, nullptr, 1, &barrier, 0, nullptr);
    if (!clustered)
        return;

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &cameraSet, 0, nullptr);
    const uint32_t maskWords = (columns * rows + DepthSlices) * words;
    vkCmdDispatch(cmd, (maskWords + WorkgroupSize - 1) / WorkgroupSize, 1, 1);

    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(cmd,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                         0,
                         0,
                         nullptr,
                         1,
                         &barrier,
                         0,
                         nullptr);
}
