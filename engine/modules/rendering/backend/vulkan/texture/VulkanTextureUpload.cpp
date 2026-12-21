#include "VulkanTextureUpload.h"

#include <cstdio>
#include <exception>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

#include "BufferUtil.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

VulkanTextureUpload::VulkanTextureUpload(VulkanBackendContext& context) : context(context)
{
    VkFenceCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    requireVulkanSuccess(vkCreateFence(context.device(), &info, nullptr, &fence),
                         "failed to create texture upload fence");
}

VulkanTextureUpload::~VulkanTextureUpload()
{
    beforeDestroyImage(pending);
    releaseStaging();
    vkDestroyFence(context.device(), fence, nullptr);
}

void VulkanTextureUpload::finish()
{
    if (!pending)
        return;
    requireVulkanSuccess(vkWaitForFences(context.device(), 1, &fence, VK_TRUE, UINT64_MAX),
                         "failed to wait for texture upload");
    vkFreeCommandBuffers(context.device(), context.commandPool(), 1, &commands);
    commands = VK_NULL_HANDLE;
    pending  = VK_NULL_HANDLE;
}

void VulkanTextureUpload::beforeDestroyImage(VkImage image) noexcept
{
    if (!pending || pending != image)
        return;
    try
    {
        finish();
        releaseStaging();
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "Texture teardown: %s\n", error.what());
    }
}

void VulkanTextureUpload::releaseStaging()
{
    if (!mapped)
        return;
    vkUnmapMemory(context.device(), memory);
    vkDestroyBuffer(context.device(), staging, nullptr);
    vkFreeMemory(context.device(), memory, nullptr);
    mapped   = nullptr;
    staging  = VK_NULL_HANDLE;
    memory   = VK_NULL_HANDLE;
    capacity = 0;
}

void VulkanTextureUpload::releaseIfComplete()
{
    if (!pending)
        return;
    const auto status = vkGetFenceStatus(context.device(), fence);
    if (status == VK_NOT_READY)
        return;
    requireVulkanSuccess(status, "failed to query texture upload fence");
    finish();
    releaseStaging();
}

void VulkanTextureUpload::submit(VkImage image, std::span<const Mip> mips)
{
    VkDeviceSize                   imageSize = 0;
    std::vector<VkBufferImageCopy> regions;
    regions.reserve(mips.size());
    for (uint32_t level = 0; level < mips.size(); ++level)
    {
        const auto& mip = mips[level];
        if (mip.bytes.size() > std::numeric_limits<VkDeviceSize>::max() - imageSize)
            throw std::runtime_error("texture payload is too large");
        VkBufferImageCopy region{};
        region.bufferOffset                = imageSize;
        region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        region.imageSubresource.mipLevel   = level;
        region.imageSubresource.layerCount = 1;
        region.imageExtent                 = {mip.width, mip.height, 1};
        regions.push_back(region);
        imageSize += mip.bytes.size();
    }

    finish();
    if (imageSize > capacity)
    {
        releaseStaging();
        BufferUtil::createMappedBuffer(context.device(),
                                       context.physicalDevice(),
                                       imageSize,
                                       VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                       staging,
                                       memory,
                                       mapped);
        capacity = imageSize;
    }
    for (size_t level = 0; level < mips.size(); ++level)
    {
        const auto bytes = mips[level].bytes;
        std::memcpy(static_cast<uint8_t*>(mapped) + regions[level].bufferOffset, bytes.data(), bytes.size());
    }

    requireVulkanSuccess(vkResetFences(context.device(), 1, &fence), "failed to reset texture upload fence");
    commands = BufferUtil::beginSingleTimeCommands(context.device(), context.commandPool());
    VkImageMemoryBarrier barrier{};
    barrier.sType                       = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex         = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex         = VK_QUEUE_FAMILY_IGNORED;
    barrier.image                       = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = static_cast<uint32_t>(mips.size());
    barrier.subresourceRange.layerCount = 1;
    barrier.oldLayout                   = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier.newLayout                   = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.dstAccessMask               = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(commands,
                         VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                         VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0,
                         0,
                         nullptr,
                         0,
                         nullptr,
                         1,
                         &barrier);
    vkCmdCopyBufferToImage(commands,
                           staging,
                           image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                           static_cast<uint32_t>(regions.size()),
                           regions.data());

    // Later draws use this same queue. Their fragment reads depend on the copy, without a host wait.
    barrier.oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(commands,
                         VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                         0,
                         0,
                         nullptr,
                         0,
                         nullptr,
                         1,
                         &barrier);
    BufferUtil::submitSingleTimeCommands(
        context.device(), context.graphicsQueue(), context.commandPool(), commands, fence);
    pending = image;
}
