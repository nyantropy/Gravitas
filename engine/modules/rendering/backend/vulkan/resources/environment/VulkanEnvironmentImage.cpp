#include "VulkanEnvironmentImage.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include "BufferUtil.h"
#include "MemoryUtil.h"
#include "VulkanBackendContext.h"
#include "VulkanResult.h"

namespace gts::vulkan
{
    VulkanEnvironmentImage::VulkanEnvironmentImage(VulkanBackendContext&     backendContext,
                                                   uint32_t                  width,
                                                   uint32_t                  height,
                                                   uint32_t                  layers,
                                                   uint32_t                  mipLevels,
                                                   VkFormat                  format,
                                                   VkImageViewType           viewType,
                                                   VkImageCreateFlags        flags,
                                                   const std::vector<float>& rgbaData)
        : backendContext(backendContext), layers(layers), mipLevels(mipLevels)
    {
        try
        {
            {
                VkImageCreateInfo imageInfo{};
                imageInfo.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
                imageInfo.flags         = flags;
                imageInfo.imageType     = VK_IMAGE_TYPE_2D;
                imageInfo.extent        = {width, height, 1};
                imageInfo.mipLevels     = mipLevels;
                imageInfo.arrayLayers   = layers;
                imageInfo.format        = format;
                imageInfo.tiling        = VK_IMAGE_TILING_OPTIMAL;
                imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                imageInfo.usage         = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
                imageInfo.samples       = VK_SAMPLE_COUNT_1_BIT;
                imageInfo.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;

                requireVulkanSuccess(vkCreateImage(backendContext.device(), &imageInfo, nullptr, &image),
                                     "failed to create environment image");

                MemoryUtil::allocateImageMemory(backendContext.device(),
                                                backendContext.physicalDevice(),
                                                image,
                                                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                                memory);
            }
            {
                VkDeviceSize   imageSize     = static_cast<VkDeviceSize>(rgbaData.size() * sizeof(float));
                VkBuffer       stagingBuffer = VK_NULL_HANDLE;
                VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
                void*          mapped        = nullptr;
                BufferUtil::createMappedBuffer(backendContext.device(),
                                               backendContext.physicalDevice(),
                                               imageSize,
                                               VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                               stagingBuffer,
                                               stagingMemory,
                                               mapped);
                std::memcpy(mapped, rgbaData.data(), static_cast<size_t>(imageSize));
                vkUnmapMemory(backendContext.device(), stagingMemory);

                try
                {
                    std::vector<VkBufferImageCopy> regions;
                    regions.reserve(static_cast<size_t>(layers) * mipLevels);
                    VkDeviceSize offset = 0;
                    for (uint32_t mip = 0; mip < mipLevels; ++mip)
                    {
                        const uint32_t mipWidth  = std::max(1u, width >> mip);
                        const uint32_t mipHeight = std::max(1u, height >> mip);
                        for (uint32_t layer = 0; layer < layers; ++layer)
                        {
                            VkBufferImageCopy region{};
                            region.bufferOffset                    = offset;
                            region.bufferRowLength                 = 0;
                            region.bufferImageHeight               = 0;
                            region.imageSubresource.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
                            region.imageSubresource.mipLevel       = mip;
                            region.imageSubresource.baseArrayLayer = layer;
                            region.imageSubresource.layerCount     = 1;
                            region.imageOffset                     = {0, 0, 0};
                            region.imageExtent                     = {mipWidth, mipHeight, 1};
                            regions.push_back(region);
                            offset += static_cast<VkDeviceSize>(mipWidth) * static_cast<VkDeviceSize>(mipHeight) * 4u *
                                      sizeof(float);
                        }
                    }

                    VkCommandBuffer commandBuffer =
                        BufferUtil::beginSingleTimeCommands(backendContext.device(), backendContext.commandPool());
                    transition(commandBuffer, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

                    vkCmdCopyBufferToImage(commandBuffer,
                                           stagingBuffer,
                                           image,
                                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                           static_cast<uint32_t>(regions.size()),
                                           regions.data());

                    transition(
                        commandBuffer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                    BufferUtil::endSingleTimeCommands(backendContext.device(),
                                                      backendContext.graphicsQueue(),
                                                      backendContext.commandPool(),
                                                      commandBuffer);
                }
                catch (...)
                {
                    vkDestroyBuffer(backendContext.device(), stagingBuffer, nullptr);
                    vkFreeMemory(backendContext.device(), stagingMemory, nullptr);
                    throw;
                }
                vkDestroyBuffer(backendContext.device(), stagingBuffer, nullptr);
                vkFreeMemory(backendContext.device(), stagingMemory, nullptr);
            }
            {
                VkImageViewCreateInfo viewInfo{};
                viewInfo.sType                           = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                viewInfo.image                           = image;
                viewInfo.viewType                        = viewType;
                viewInfo.format                          = format;
                viewInfo.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
                viewInfo.subresourceRange.baseMipLevel   = 0;
                viewInfo.subresourceRange.levelCount     = mipLevels;
                viewInfo.subresourceRange.baseArrayLayer = 0;
                viewInfo.subresourceRange.layerCount     = layers;

                requireVulkanSuccess(vkCreateImageView(backendContext.device(), &viewInfo, nullptr, &imageView),
                                     "failed to create environment image view");
            }
            {
                VkSamplerCreateInfo samplerInfo{};
                samplerInfo.sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
                samplerInfo.magFilter               = VK_FILTER_LINEAR;
                samplerInfo.minFilter               = VK_FILTER_LINEAR;
                samplerInfo.addressModeU            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
                samplerInfo.addressModeV            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
                samplerInfo.addressModeW            = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
                samplerInfo.anisotropyEnable        = VK_FALSE;
                samplerInfo.maxAnisotropy           = 1.0f;
                samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
                samplerInfo.unnormalizedCoordinates = VK_FALSE;
                samplerInfo.compareEnable           = VK_FALSE;
                samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
                samplerInfo.mipmapMode = mipLevels > 1 ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
                samplerInfo.minLod     = 0.0f;
                samplerInfo.maxLod     = static_cast<float>(mipLevels - 1u);

                requireVulkanSuccess(vkCreateSampler(backendContext.device(), &samplerInfo, nullptr, &sampler),
                                     "failed to create environment sampler");
            }
        }
        catch (...)
        {
            releaseResources();
            throw;
        }
    }

    VulkanEnvironmentImage::~VulkanEnvironmentImage()
    {
        releaseResources();
    }

    VkImageView VulkanEnvironmentImage::getImageView() const
    {
        return imageView;
    }

    VkSampler VulkanEnvironmentImage::getSampler() const
    {
        return sampler;
    }

    void
    VulkanEnvironmentImage::transition(VkCommandBuffer commandBuffer, VkImageLayout oldLayout, VkImageLayout newLayout)
    {
        VkImageMemoryBarrier barrier{};
        barrier.sType                           = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.oldLayout                       = oldLayout;
        barrier.newLayout                       = newLayout;
        barrier.srcQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex             = VK_QUEUE_FAMILY_IGNORED;
        barrier.image                           = image;
        barrier.subresourceRange.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT;
        barrier.subresourceRange.baseMipLevel   = 0;
        barrier.subresourceRange.levelCount     = mipLevels;
        barrier.subresourceRange.baseArrayLayer = 0;
        barrier.subresourceRange.layerCount     = layers;

        VkPipelineStageFlags sourceStage      = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        VkPipelineStageFlags destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        {
            barrier.srcAccessMask = 0;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        }
        else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
                 newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        {
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            sourceStage           = VK_PIPELINE_STAGE_TRANSFER_BIT;
            destinationStage      = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        }
        else
        {
            throw std::runtime_error("unsupported environment image transition");
        }

        vkCmdPipelineBarrier(commandBuffer, sourceStage, destinationStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    }

} // namespace gts::vulkan

namespace gts::vulkan
{
    void VulkanEnvironmentImage::releaseResources()
    {
        VkDevice device = backendContext.device();
        if (sampler != VK_NULL_HANDLE)
            vkDestroySampler(device, sampler, nullptr);
        if (imageView != VK_NULL_HANDLE)
            vkDestroyImageView(device, imageView, nullptr);
        if (image != VK_NULL_HANDLE)
            vkDestroyImage(device, image, nullptr);
        if (memory != VK_NULL_HANDLE)
            vkFreeMemory(device, memory, nullptr);
    }
} // namespace gts::vulkan
