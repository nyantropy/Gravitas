#include "VulkanTexture.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>
#include <stb_image.h>
#include "VulkanBackendContext.h"
#include "VulkanResult.h"
#include "BufferUtil.h"
#include "MemoryUtil.h"

namespace
{
    VkFilter vkFilter(gts::rendering::TextureFilter filter)
    {
        return filter == gts::rendering::TextureFilter::Nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
    }
    VkSamplerAddressMode vkAddressMode(gts::rendering::TextureAddressMode mode)
    {
        return mode == gts::rendering::TextureAddressMode::ClampToEdge ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
                                                                       : VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
    void transitionImageLayoutMips(VkDevice      device,
                                   VkCommandPool commandPool,
                                   VkQueue       graphicsQueue,
                                   VkImage       image,
                                   uint32_t      mipLevels,
                                   VkImageLayout oldLayout,
                                   VkImageLayout newLayout)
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
        barrier.subresourceRange.layerCount     = 1;

        VkPipelineStageFlags sourceStage      = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        VkPipelineStageFlags destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;

        if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL)
        {
            barrier.srcAccessMask = 0;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            sourceStage           = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
            destinationStage      = VK_PIPELINE_STAGE_TRANSFER_BIT;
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
            throw std::invalid_argument("unsupported layout transition!");
        }

        const VkCommandBuffer commandBuffer = BufferUtil::beginSingleTimeCommands(device, commandPool);
        vkCmdPipelineBarrier(commandBuffer, sourceStage, destinationStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);

        BufferUtil::endSingleTimeCommands(device, graphicsQueue, commandPool, commandBuffer);
    }
} // namespace
struct VulkanTexture::MipUpload
{
    uint32_t                 width;
    uint32_t                 height;
    std::span<const uint8_t> bytes;
};

VulkanTexture::VulkanTexture(VulkanBackendContext& backendContext,
                             const std::string&    path,
                             bool                  nearestFilter,
                             bool                  clampToEdge,
                             TextureColorSpace     colorSpace)
    : backendContext(backendContext),
      textureFormat(colorSpace == TextureColorSpace::SRgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM)
{
    int                                                  texWidth = 0, texHeight = 0, texChannels = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load(path.c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha), stbi_image_free);
    if (!pixels || texWidth <= 0 || texHeight <= 0)
        throw std::runtime_error("failed to load texture image: " + path);
    width                   = texWidth;
    height                  = texHeight;
    const size_t texelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (texelCount > std::numeric_limits<size_t>::max() / 4)
        throw std::runtime_error("source texture is too large");
    // Grayscale font-atlas post-processing:
    // stbi_load expands a 1-channel (grayscale) PNG to RGBA with A=255 always.
    // The fragment shader discards on color.a < 0.1, so without this step the
    // black background would render as opaque black rather than transparent.
    // Solution: use the luminance value as alpha and set RGB to white so the
    // sampled colour is always white with variable opacity (black → transparent,
    // white → opaque white).  Only applied to pixel textures from a grayscale source.

    if (nearestFilter && texChannels == 1)
    {
        stbi_uc* p = pixels.get();
        for (size_t i = 0; i < texelCount; ++i, p += 4)
        {
            const stbi_uc lum = p[0]; // R == G == B == original gray value
            p[0]              = 255;
            p[1]              = 255;
            p[2]              = 255;
            p[3]              = lum; // alpha = luminance: black → 0 (transparent), white → 255
        }
    }
    gts::rendering::TextureSamplerDesc samplerDesc;
    samplerDesc.minFilter =
        nearestFilter ? gts::rendering::TextureFilter::Nearest : gts::rendering::TextureFilter::Linear;
    samplerDesc.magFilter = samplerDesc.minFilter;
    samplerDesc.mipmapMode =
        nearestFilter ? gts::rendering::TextureMipmapMode::Nearest : gts::rendering::TextureMipmapMode::Linear;
    samplerDesc.addressU      = (nearestFilter || clampToEdge) ? gts::rendering::TextureAddressMode::ClampToEdge
                                                               : gts::rendering::TextureAddressMode::Repeat;
    samplerDesc.addressV      = samplerDesc.addressU;
    samplerDesc.addressW      = samplerDesc.addressU;
    samplerDesc.maxAnisotropy = nearestFilter ? 1.0f : 0.0f;
    const MipUpload mip{
        static_cast<uint32_t>(width), static_cast<uint32_t>(height), std::span(pixels.get(), texelCount * 4)};
    try
    {
        uploadTextureImage(std::span(&mip, 1));
        createTextureImageView();
        createTextureSampler(samplerDesc);
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

VulkanTexture::VulkanTexture(VulkanBackendContext& backendContext, const gts::rendering::TextureAssetData& asset)
    : backendContext(backendContext), mipLevels(asset.mipCount)
{
    if (asset.width == 0 || asset.height == 0 || asset.width > static_cast<uint32_t>(std::numeric_limits<int>::max()) ||
        asset.height > static_cast<uint32_t>(std::numeric_limits<int>::max()) || asset.mipCount == 0 ||
        asset.mips.size() != asset.mipCount || asset.mipCount > std::bit_width(std::max(asset.width, asset.height)))
        throw std::runtime_error("invalid cooked texture asset");
    switch (asset.format)
    {
    case gts::rendering::TextureAssetFormat::RGBA8_SRgb:
        textureFormat = VK_FORMAT_R8G8B8A8_SRGB;
        break;
    case gts::rendering::TextureAssetFormat::RGBA8_UNorm:
        textureFormat = VK_FORMAT_R8G8B8A8_UNORM;
        break;
    default:
        throw std::runtime_error("unsupported cooked texture format");
    }
    width  = static_cast<int>(asset.width);
    height = static_cast<int>(asset.height);
    std::vector<MipUpload> mips;
    mips.reserve(asset.mips.size());
    for (uint32_t level = 0; level < mipLevels; ++level)
    {
        const auto& mip = asset.mips[level];
        if (mip.width != std::max(1u, asset.width >> level) || mip.height != std::max(1u, asset.height >> level) ||
            static_cast<uint64_t>(mip.width) * mip.height * 4u != mip.bytes.size())
            throw std::runtime_error("invalid cooked texture mip payload");
        mips.push_back({mip.width, mip.height, mip.bytes});
    }
    try
    {
        uploadTextureImage(mips);
        createTextureImageView();
        createTextureSampler(asset.defaultSampler);
    }
    catch (...)
    {
        releaseResources();
        throw;
    }
}

VulkanTexture::~VulkanTexture()
{
    releaseResources();
}
void VulkanTexture::releaseResources()
{
    vkDestroySampler(backendContext.device(), textureSampler, nullptr);
    vkDestroyImageView(backendContext.device(), textureImageView, nullptr);
    vkDestroyImage(backendContext.device(), textureImage, nullptr);
    vkFreeMemory(backendContext.device(), textureImageMemory, nullptr);
}
VkImageView VulkanTexture::getTextureImageView() const
{
    return textureImageView;
}
VkSampler VulkanTexture::getTextureSampler() const
{
    return textureSampler;
}
int VulkanTexture::getWidth() const
{
    return width;
}
int VulkanTexture::getHeight() const
{
    return height;
}

void VulkanTexture::createTextureImageView()
{
    VkImageViewCreateInfo info{};
    info.sType                       = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    info.image                       = textureImage;
    info.viewType                    = VK_IMAGE_VIEW_TYPE_2D;
    info.format                      = textureFormat;
    info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    info.subresourceRange.levelCount = mipLevels;
    info.subresourceRange.layerCount = 1;
    requireVulkanSuccess(vkCreateImageView(backendContext.device(), &info, nullptr, &textureImageView),
                         "failed to create texture image view");
}
void VulkanTexture::createTextureSampler(const gts::rendering::TextureSamplerDesc& samplerDesc)
{
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(backendContext.physicalDevice(), &properties);

    const VkFilter            magFilter = vkFilter(samplerDesc.magFilter);
    const VkFilter            minFilter = vkFilter(samplerDesc.minFilter);
    const VkSamplerMipmapMode mipmapMode =
        (samplerDesc.mipmapMode == gts::rendering::TextureMipmapMode::Nearest ? VK_SAMPLER_MIPMAP_MODE_NEAREST
                                                                              : VK_SAMPLER_MIPMAP_MODE_LINEAR);
    const VkSamplerAddressMode addressU         = vkAddressMode(samplerDesc.addressU);
    const VkSamplerAddressMode addressV         = vkAddressMode(samplerDesc.addressV);
    const VkSamplerAddressMode addressW         = vkAddressMode(samplerDesc.addressW);
    const bool                 enableAnisotropy = samplerDesc.maxAnisotropy <= 0.0f || samplerDesc.maxAnisotropy > 1.0f;
    const float                requestedAnisotropy =
        samplerDesc.maxAnisotropy <= 0.0f ? properties.limits.maxSamplerAnisotropy : samplerDesc.maxAnisotropy;

    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType            = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter        = magFilter;
    samplerInfo.minFilter        = minFilter;
    samplerInfo.addressModeU     = addressU;
    samplerInfo.addressModeV     = addressV;
    samplerInfo.addressModeW     = addressW;
    samplerInfo.anisotropyEnable = enableAnisotropy ? VK_TRUE : VK_FALSE;
    samplerInfo.maxAnisotropy =
        enableAnisotropy ? std::min(requestedAnisotropy, properties.limits.maxSamplerAnisotropy) : 1.0f;
    samplerInfo.borderColor             = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
    samplerInfo.unnormalizedCoordinates = VK_FALSE;
    samplerInfo.compareEnable           = VK_FALSE;
    samplerInfo.compareOp               = VK_COMPARE_OP_ALWAYS;
    samplerInfo.mipmapMode              = mipmapMode;
    samplerInfo.minLod                  = 0.0f;
    samplerInfo.maxLod                  = mipLevels > 0 ? static_cast<float>(mipLevels - 1u) : 0.0f;

    requireVulkanSuccess(vkCreateSampler(backendContext.device(), &samplerInfo, nullptr, &textureSampler),
                         "failed to create texture sampler");
}

void VulkanTexture::uploadTextureImage(std::span<const MipUpload> mips)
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
    VkBuffer       staging       = VK_NULL_HANDLE;
    VkDeviceMemory stagingMemory = VK_NULL_HANDLE;
    void*          mapped        = nullptr;
    BufferUtil::createMappedBuffer(backendContext.device(),
                                   backendContext.physicalDevice(),
                                   imageSize,
                                   VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                   staging,
                                   stagingMemory,
                                   mapped);
    VkDeviceSize offset = 0;
    for (const auto& mip : mips)
    {
        std::memcpy(static_cast<uint8_t*>(mapped) + offset, mip.bytes.data(), mip.bytes.size());
        offset += mip.bytes.size();
    }
    vkUnmapMemory(backendContext.device(), stagingMemory);
    try
    {
        VkImageCreateInfo info{};
        info.sType         = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        info.imageType     = VK_IMAGE_TYPE_2D;
        info.extent        = {static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1};
        info.mipLevels     = mipLevels;
        info.arrayLayers   = 1;
        info.format        = textureFormat;
        info.tiling        = VK_IMAGE_TILING_OPTIMAL;
        info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        info.usage         = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        info.samples       = VK_SAMPLE_COUNT_1_BIT;
        info.sharingMode   = VK_SHARING_MODE_EXCLUSIVE;
        requireVulkanSuccess(vkCreateImage(backendContext.device(), &info, nullptr, &textureImage),
                             "failed to create texture image");
        MemoryUtil::allocateImageMemory(backendContext.device(),
                                        backendContext.physicalDevice(),
                                        textureImage,
                                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                        textureImageMemory);
        transitionImageLayoutMips(backendContext.device(),
                                  backendContext.commandPool(),
                                  backendContext.graphicsQueue(),
                                  textureImage,
                                  mipLevels,
                                  VK_IMAGE_LAYOUT_UNDEFINED,
                                  VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        const VkCommandBuffer commands =
            BufferUtil::beginSingleTimeCommands(backendContext.device(), backendContext.commandPool());
        vkCmdCopyBufferToImage(commands,
                               staging,
                               textureImage,
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                               static_cast<uint32_t>(regions.size()),
                               regions.data());
        BufferUtil::endSingleTimeCommands(
            backendContext.device(), backendContext.graphicsQueue(), backendContext.commandPool(), commands);
        transitionImageLayoutMips(backendContext.device(),
                                  backendContext.commandPool(),
                                  backendContext.graphicsQueue(),
                                  textureImage,
                                  mipLevels,
                                  VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                  VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    catch (...)
    {
        vkDestroyBuffer(backendContext.device(), staging, nullptr);
        vkFreeMemory(backendContext.device(), stagingMemory, nullptr);
        throw;
    }
    vkDestroyBuffer(backendContext.device(), staging, nullptr);
    vkFreeMemory(backendContext.device(), stagingMemory, nullptr);
}
